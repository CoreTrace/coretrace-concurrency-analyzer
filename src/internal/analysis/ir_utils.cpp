// SPDX-License-Identifier: Apache-2.0
#include "ir_utils.hpp"

#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>

#include <llvm/Analysis/AliasAnalysis.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/MemoryLocation.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/Value.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Support/raw_ostream.h>

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <vector>

namespace ctrace::concurrency::internal::analysis
{
    namespace
    {
        /// Prefix of a lock named after a parameter of the enclosing function.
        constexpr std::string_view kParameterLockPrefix = "%arg";

        /// A local object is named after its storage, marked apart from the same storage read
        /// as a pointer variable: the variable and what it points at are different objects.
        std::string localObjectName(const llvm::AllocaInst& storage)
        {
            const std::optional<std::string> storageId = canonicalStorageGroupId(storage);
            return storageId.has_value() ? "object:" + *storageId : std::string();
        }

        std::string normalizeValueName(llvm::StringRef name)
        {
            if (name.starts_with("\x01"))
                name = name.drop_front();
            return name.str();
        }

        bool canIgnoreLocalSlotUser(const llvm::User& user)
        {
            if (llvm::isa<llvm::DbgInfoIntrinsic>(user))
                return true;

            const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(&user);
            if (intrinsic == nullptr)
                return false;

            switch (intrinsic->getIntrinsicID())
            {
            case llvm::Intrinsic::lifetime_start:
            case llvm::Intrinsic::lifetime_end:
            case llvm::Intrinsic::dbg_declare:
            case llvm::Intrinsic::dbg_value:
            case llvm::Intrinsic::dbg_assign:
                return true;
            default:
                return false;
            }
        }

        struct AccessPathWalk;
        const llvm::Value* followLocalPointerCopy(const llvm::LoadInst& load,
                                                  llvm::SmallPtrSetImpl<const llvm::Value*>& seen,
                                                  AccessPathWalk* walk);
        const llvm::Value*
        followStoredPointerValue(const llvm::LoadInst& load,
                                 llvm::SmallPtrSetImpl<const llvm::Value*>& seen);

        std::string printValueOperand(const llvm::Value& value)
        {
            std::string rendered;
            llvm::raw_string_ostream stream(rendered);
            value.printAsOperand(stream, false);
            return stream.str();
        }

        // An unnamed alloca has no textual name, and printAsOperand would supply one -- at the
        // cost of building a module-wide SlotTracker on every call, which walks every metadata
        // node in the module. All this identifier has to do is separate one stack slot from
        // another within a function and stay the same across runs, which its position does.
        std::string allocaSlotId(const llvm::AllocaInst& alloca)
        {
            if (alloca.hasName())
                return std::string(alloca.getName());

            std::size_t index = 0;
            for (const llvm::BasicBlock& block : *alloca.getFunction())
            {
                for (const llvm::Instruction& instruction : block)
                {
                    if (&instruction == &alloca)
                        return "%" + std::to_string(index);
                    if (llvm::isa<llvm::AllocaInst>(instruction))
                        ++index;
                }
            }
            return "%?";
        }

        template <typename GEPType> std::string printGepIndices(const GEPType& gep)
        {
            std::string rendered;
            for (const llvm::Value* index : gep.indices())
            {
                rendered += "[";
                if (const auto* constantIndex = llvm::dyn_cast<llvm::ConstantInt>(index))
                    rendered += std::to_string(constantIndex->getSExtValue());
                else
                    rendered += "*";
                rendered += "]";
            }
            return rendered;
        }

        SourceLocation sourceLocationFromDebugLocation(const llvm::DILocation& debugLocation,
                                                       std::string_view fallbackFunction)
        {
            SourceLocation location;
            location.function = std::string(fallbackFunction);

            if (const llvm::DISubprogram* subprogram = debugLocation.getScope()->getSubprogram())
            {
                if (!subprogram->getName().empty())
                    location.function = subprogram->getName().str();
            }

            location.line = debugLocation.getLine();
            location.column = debugLocation.getColumn();
            location.endLine = location.line;
            location.endColumn = location.column;

            const std::string filename = debugLocation.getFilename().str();
            const std::string directory = debugLocation.getDirectory().str();
            if (filename.empty())
                return location;

            std::filesystem::path filePath(filename);
            if (!directory.empty() && filePath.is_relative())
                filePath = std::filesystem::path(directory) / filePath;
            location.file = filePath.lexically_normal().string();
            return location;
        }

        /// Collected while walking from an access back to its root: the accumulated byte offset,
        /// and whether any traversed type is a synchronization primitive.
        struct AccessPathWalk
        {
            const llvm::DataLayout* layout = nullptr;
            bool touchesSyncPrimitive = false;
            bool touchesRecursiveLock = false;
            bool hasKnownOffset = true;
            std::int64_t byteOffset = 0;
            /// Size of the object the pointer designates, settled by the innermost indexing step
            /// that names one: a field, or the array an element belongs to. It bounds a coarse
            /// effect inferred for a call, which would otherwise cover the whole root and collide
            /// with every sibling field. Unset while only pointer arithmetic has been seen; zero
            /// once settled means unknown.
            std::optional<std::uint64_t> designatedSize;
            /// Type of the object the pointer designates, settled with its size; null while that
            /// is unknown.
            llvm::Type* designatedType = nullptr;
            /// How far into the designated object the pointer sits. Non-zero for a pointer to an
            /// array element, which whoever receives it may move to any other element, on either
            /// side.
            std::int64_t designatedDisplacement = 0;
            /// Whether the walk may end at a local variable. Only the analyses naming a local
            /// object handed to a thread ask for that; everyone else stops short of locals.
            bool acceptsLocalStorage = false;
            /// The offset as a function of an integer parameter, while every variable index seen
            /// is that parameter; empty once another one appears.
            std::optional<LinearIndex> index = LinearIndex{};

            [[nodiscard]] MemoryRegion region(std::uint64_t byteSize = 0) const
            {
                return MemoryRegion{
                    .hasKnownOffset = hasKnownOffset,
                    .byteOffset = byteOffset,
                    .byteSize = byteSize,
                };
            }

            [[nodiscard]] MemoryRegion designatedRegion() const
            {
                return MemoryRegion{
                    .hasKnownOffset = hasKnownOffset,
                    .byteOffset = byteOffset - designatedDisplacement,
                    .byteSize = designatedSize.value_or(0),
                };
            }
        };

        bool isSyncPrimitiveTypeName(llvm::StringRef name)
        {
            static constexpr std::string_view posixTypes[] = {
                "pthread_mutex_t",
                "pthread_rwlock_t",
                "pthread_cond_t",
                "pthread_spinlock_t",
                "pthread_barrier_t",
                "pthread_once_t",
                "pthread_mutexattr_t",
                "pthread_attr_t",
                "pthread_rwlockattr_t",
                "pthread_condattr_t",
                "sem_t",
            };
            for (const std::string_view posixType : posixTypes)
            {
                if (name.contains(posixType))
                    return true;
            }

            if (!name.contains("std::"))
                return false;

            static constexpr std::string_view stdTypes[] = {
                "::mutex",      "recursive_mutex",    "timed_mutex",
                "shared_mutex", "shared_timed_mutex", "condition_variable",
                "once_flag",    "counting_semaphore", "binary_semaphore",
                "::latch",      "::barrier",
            };
            for (const std::string_view stdType : stdTypes)
            {
                if (name.contains(stdType))
                    return true;
            }

            return false;
        }

        bool isRecursiveLockTypeName(llvm::StringRef name)
        {
            return name.contains("recursive_mutex") || name.contains("recursive_timed_mutex");
        }

        llvm::StringRef structuralTypeName(const llvm::Type* type)
        {
            const auto* structType = llvm::dyn_cast_or_null<llvm::StructType>(type);
            if (structType == nullptr || !structType->hasName())
                return {};

            return structType->getName();
        }

        /// Depth bound for looking through transparent wrappers. libstdc++ lowers its lock types
        /// to an unnamed struct holding nothing but the POSIX primitive, so the recognizable name
        /// sits below the type the pointer designates; libc++ names the outer type directly.
        constexpr unsigned kMaxTypeNestingDepth = 4;

        template <typename Predicate>
        bool matchesNestedTypeName(const llvm::Type* type, Predicate&& matches, unsigned depth = 0)
        {
            if (type == nullptr || depth > kMaxTypeNestingDepth)
                return false;

            if (const llvm::StringRef name = structuralTypeName(type);
                !name.empty() && matches(name))
            {
                return true;
            }

            if (const auto* arrayType = llvm::dyn_cast<llvm::ArrayType>(type))
                return matchesNestedTypeName(arrayType->getElementType(), matches, depth + 1);

            // Only a single-member struct is a wrapper. A user aggregate that merely *contains*
            // a mutex next to its data is not a lock: treating it as one would stop tracking the
            // data it guards.
            const auto* structType = llvm::dyn_cast<llvm::StructType>(type);
            if (structType == nullptr || structType->getNumElements() != 1)
                return false;

            return matchesNestedTypeName(structType->getElementType(0), matches, depth + 1);
        }

        bool isSynchronizationPrimitiveType(const llvm::Type* type)
        {
            return matchesNestedTypeName(type, isSyncPrimitiveTypeName);
        }

        bool isRecursiveLockType(const llvm::Type* type)
        {
            return matchesNestedTypeName(type, isRecursiveLockTypeName);
        }

        void noteTraversedType(AccessPathWalk& walk, const llvm::Type* type)
        {
            if (isSynchronizationPrimitiveType(type))
                walk.touchesSyncPrimitive = true;
            if (isRecursiveLockType(type))
                walk.touchesRecursiveLock = true;
        }

        std::uint64_t storeSizeOf(const AccessPathWalk& walk, llvm::Type* type)
        {
            if (walk.layout == nullptr || type == nullptr || !type->isSized())
                return 0;

            return walk.layout->getTypeStoreSize(type).getFixedValue();
        }

        /// Settles the designated object as one of `type`. A pointer moved outside it by pointer
        /// arithmetic no longer points into it, so what it designates becomes unknown.
        void settleDesignatedObject(AccessPathWalk& walk, llvm::Type* type)
        {
            const std::uint64_t size = storeSizeOf(walk, type);
            const std::int64_t displacement = walk.designatedDisplacement;
            const bool staysInside =
                displacement >= 0 && static_cast<std::uint64_t>(displacement) < size;
            const bool pointsInside = displacement == 0 || staysInside;
            walk.designatedSize = pointsInside ? size : 0;
            walk.designatedType = pointsInside ? type : nullptr;
        }

        /// Settles what the pointer designates, from one indexing step of the walk.
        ///
        /// A step ending on a field index designates that field. A step ending on a run of array
        /// indices designates the array the run starts in, and the pointer sits that far into
        /// it. A run starting at the first index is pointer arithmetic: it moves a pointer that
        /// already designated an object, which a step further out, or the root, names.
        template <typename GEPType>
        void noteDesignatedObject(AccessPathWalk& walk, const GEPType& gep)
        {
            bool endsInArrayRun = false;
            bool runIsPointerArithmetic = false;
            llvm::Type* runArray = nullptr;
            llvm::Type* selectedSoFar = nullptr;
            std::int64_t runDisplacement = 0;
            bool isFirstIndex = true;
            for (auto step = llvm::gep_type_begin(gep); step != llvm::gep_type_end(gep); ++step)
            {
                if (step.isStruct())
                {
                    endsInArrayRun = false;
                }
                else
                {
                    if (!endsInArrayRun)
                    {
                        endsInArrayRun = true;
                        runIsPointerArithmetic = isFirstIndex;
                        runArray = selectedSoFar;
                        runDisplacement = 0;
                    }

                    // A variable index already makes the offset, and so the region, unknown.
                    const auto* index = llvm::dyn_cast<llvm::ConstantInt>(step.getOperand());
                    if (index != nullptr && walk.layout != nullptr)
                    {
                        runDisplacement +=
                            index->getSExtValue() *
                            static_cast<std::int64_t>(
                                step.getSequentialElementStride(*walk.layout).getFixedValue());
                    }
                }

                selectedSoFar = step.getIndexedType();
                isFirstIndex = false;
            }

            if (!endsInArrayRun)
            {
                settleDesignatedObject(walk, gep.getResultElementType());
                return;
            }

            walk.designatedDisplacement += runDisplacement;
            if (!runIsPointerArithmetic)
                settleDesignatedObject(walk, runArray);
        }

        template <typename GEPType> void noteGepTypes(AccessPathWalk& walk, const GEPType& gep)
        {
            noteTraversedType(walk, gep.getSourceElementType());
            noteTraversedType(walk, gep.getResultElementType());

            // The walk runs from the access towards the root, so the first step that names an
            // object is the innermost and the most precise.
            if (!walk.designatedSize.has_value())
                noteDesignatedObject(walk, gep);
        }
    } // namespace

    const llvm::Value* stripCastsKeepingIndexing(const llvm::Value* value)
    {
        while (value != nullptr)
        {
            if (llvm::isa<llvm::GEPOperator>(value))
                return value;

            const llvm::Value* stripped = value->stripPointerCastsAndAliases();
            if (stripped == value)
                return value;

            value = stripped;
        }

        return value;
    }

    namespace
    {
        /// Folds the GEP into the running byte offset. A variable index makes the offset unknown,
        /// which keeps the region conservatively overlapping every sibling.
        void accumulateGepOffset(AccessPathWalk& walk, const llvm::GEPOperator& gep)
        {
            if (!walk.hasKnownOffset)
                return;

            if (walk.layout == nullptr)
            {
                walk.hasKnownOffset = false;
                return;
            }

            llvm::APInt offset(walk.layout->getIndexTypeSizeInBits(gep.getType()), 0);
            if (!gep.accumulateConstantOffset(*walk.layout, offset))
            {
                walk.hasKnownOffset = false;
                return;
            }

            walk.byteOffset += offset.getSExtValue();
        }

        /// Folds the GEP into the offset as a function of an integer parameter. The walk keeps it
        /// only while the one variable index it meets is a parameter as the function received it:
        /// any other, one the function computes, fixes or reads, leaves the offset unknown.
        void accumulateGepIndex(AccessPathWalk& walk, const llvm::GEPOperator& gep)
        {
            if (!walk.index.has_value())
                return;

            if (walk.layout == nullptr)
            {
                walk.index.reset();
                return;
            }

            const unsigned width = walk.layout->getIndexTypeSizeInBits(gep.getType());
            llvm::SmallMapVector<llvm::Value*, llvm::APInt, 4> variableOffsets;
            llvm::APInt constantOffset(width, 0);
            if (!gep.collectOffset(*walk.layout, width, variableOffsets, constantOffset))
            {
                walk.index.reset();
                return;
            }

            walk.index = substituteLinearIndex(
                LinearIndex{.scale = 1, .offset = constantOffset.getSExtValue()}, *walk.index);
            for (const auto& [variable, scale] : variableOffsets)
            {
                const std::optional<LinearIndex> value = resolveLinearIndex(*variable);
                if (!walk.index.has_value() || walk.index->parameter.has_value() ||
                    !value.has_value() || !value->parameter.has_value())
                {
                    walk.index.reset();
                    return;
                }

                walk.index = substituteLinearIndex(
                    LinearIndex{.scale = scale.getSExtValue(), .offset = walk.index->offset},
                    *value);
            }
        }

        /// Resolves a call result only when every normal return names the same function.
        /// This includes lambda conversion operators without depending on their ABI names.
        /// Arguments and other computed returns stay unresolved: they belong to the callee's
        /// context and cannot be treated as values in the caller without substitution.
        const llvm::Function* constantReturnedFunction(const llvm::CallBase& call)
        {
            const auto* callee = llvm::dyn_cast<llvm::Function>(
                call.getCalledOperand()->stripPointerCastsAndAliases());
            if (callee == nullptr || callee->isDeclaration() || callee->isInterposable())
                return nullptr;

            const llvm::Function* result = nullptr;
            for (const llvm::BasicBlock& block : *callee)
            {
                const auto* ret = llvm::dyn_cast<llvm::ReturnInst>(block.getTerminator());
                if (ret == nullptr)
                    continue;

                const llvm::Value* returnedValue = ret->getReturnValue();
                if (returnedValue == nullptr)
                    return nullptr;

                const auto* candidate =
                    llvm::dyn_cast<llvm::Function>(returnedValue->stripPointerCastsAndAliases());
                if (candidate == nullptr || (result != nullptr && result != candidate))
                    return nullptr;

                result = candidate;
            }

            return result;
        }

        const llvm::Value* resolveCopiedValue(const llvm::Value& value,
                                              llvm::SmallPtrSetImpl<const llvm::Value*>& seen,
                                              AccessPathWalk* walk = nullptr)
        {
            const llvm::Value* current = stripCastsKeepingIndexing(&value);
            while (current != nullptr)
            {
                if (!seen.insert(current).second)
                    return nullptr;

                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(current))
                {
                    if (walk != nullptr)
                    {
                        noteTraversedType(*walk, global->getValueType());
                        if (!walk->designatedSize.has_value())
                            settleDesignatedObject(*walk, global->getValueType());
                    }
                    return current;
                }

                if (llvm::isa<llvm::Argument>(current) || llvm::isa<llvm::Function>(current))
                    return current;

                if (const auto* storage = llvm::dyn_cast<llvm::AllocaInst>(current))
                {
                    if (walk == nullptr || !walk->acceptsLocalStorage)
                        return nullptr;

                    noteTraversedType(*walk, storage->getAllocatedType());
                    if (!walk->designatedSize.has_value())
                        settleDesignatedObject(*walk, storage->getAllocatedType());
                    return current;
                }

                if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(current))
                {
                    if (walk != nullptr)
                    {
                        noteGepTypes(*walk, *gep);
                        accumulateGepOffset(*walk, *gep);
                        accumulateGepIndex(*walk, *gep);
                    }
                    current = stripCastsKeepingIndexing(gep->getPointerOperand());
                    continue;
                }

                if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(current))
                    return followLocalPointerCopy(*load, seen, walk);

                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(current))
                    return constantReturnedFunction(*call);

                return nullptr;
            }

            return nullptr;
        }

        /// Follows a pointer read back from the local variable it was stored in. The indexing that
        /// produced the stored pointer belongs to the same access path as the indexing applied
        /// after the read, so the walk goes on through it.
        const llvm::Value* followLocalPointerCopy(const llvm::LoadInst& load,
                                                  llvm::SmallPtrSetImpl<const llvm::Value*>& seen,
                                                  AccessPathWalk* walk)
        {
            const llvm::Value* slot = load.getPointerOperand()->stripPointerCastsAndAliases();
            const auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(slot);
            if (alloca == nullptr || !seen.insert(alloca).second)
                return nullptr;

            const llvm::Value* storedValue = nullptr;
            for (const llvm::User* user : alloca->users())
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                {
                    if (store->getPointerOperand()->stripPointerCastsAndAliases() != alloca)
                        return nullptr;

                    const llvm::Value* candidate =
                        stripCastsKeepingIndexing(store->getValueOperand());
                    if (storedValue == nullptr)
                        storedValue = candidate;
                    else if (storedValue != candidate)
                        return nullptr;
                    continue;
                }

                if (const auto* localLoad = llvm::dyn_cast<llvm::LoadInst>(user))
                {
                    if (localLoad->getPointerOperand()->stripPointerCastsAndAliases() != alloca)
                        return nullptr;
                    continue;
                }

                if (canIgnoreLocalSlotUser(*user))
                    continue;

                return nullptr;
            }

            if (storedValue == nullptr)
                return nullptr;

            return resolveCopiedValue(*storedValue, seen, walk);
        }

        const llvm::Value* followStoredPointerValue(const llvm::LoadInst& load,
                                                    llvm::SmallPtrSetImpl<const llvm::Value*>& seen)
        {
            const llvm::Value* slot = load.getPointerOperand()->stripPointerCastsAndAliases();
            const auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(slot);
            if (alloca == nullptr || !seen.insert(alloca).second)
                return nullptr;

            const llvm::Value* storedValue = nullptr;
            for (const llvm::User* user : alloca->users())
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                {
                    if (store->getPointerOperand()->stripPointerCastsAndAliases() != alloca)
                        return nullptr;

                    const llvm::Value* candidate =
                        stripCastsKeepingIndexing(store->getValueOperand());
                    if (storedValue == nullptr)
                        storedValue = candidate;
                    else if (storedValue != candidate)
                        return nullptr;
                    continue;
                }

                if (const auto* localLoad = llvm::dyn_cast<llvm::LoadInst>(user))
                {
                    if (localLoad->getPointerOperand()->stripPointerCastsAndAliases() != alloca)
                        return nullptr;
                    continue;
                }

                if (canIgnoreLocalSlotUser(*user))
                    continue;

                return nullptr;
            }

            return storedValue;
        }

        std::optional<AliasProvenance> aliasProvenanceFromResult(llvm::AliasResult aliasResult)
        {
            switch (aliasResult)
            {
            case llvm::AliasResult::NoAlias:
                return std::nullopt;
            case llvm::AliasResult::MustAlias:
                return AliasProvenance::MustAlias;
            case llvm::AliasResult::MayAlias:
            case llvm::AliasResult::PartialAlias:
                return AliasProvenance::MayAlias;
            }
            return std::nullopt;
        }
    } // namespace

    std::optional<std::filesystem::path> primarySourceRoot(const llvm::Module& module)
    {
        for (const llvm::DICompileUnit* compileUnit : module.debug_compile_units())
        {
            if (compileUnit == nullptr || compileUnit->getFile() == nullptr)
                continue;

            std::filesystem::path filePath(compileUnit->getFile()->getFilename().str());
            const std::string directory = compileUnit->getFile()->getDirectory().str();
            if (!directory.empty() && filePath.is_relative())
                filePath = std::filesystem::path(directory) / filePath;
            filePath = filePath.lexically_normal();
            if (!filePath.empty())
                return filePath.parent_path();
        }

        return std::nullopt;
    }

    bool isLikelyUserLocation(const SourceLocation& location,
                              const std::optional<std::filesystem::path>& sourceRoot)
    {
        if (location.file.empty() || !sourceRoot.has_value())
            return false;

        const std::filesystem::path filePath =
            std::filesystem::path(location.file).lexically_normal();
        const std::filesystem::path relativePath = filePath.lexically_relative(*sourceRoot);
        return !relativePath.empty() && *relativePath.begin() != "..";
    }

    bool canBeSharedState(const llvm::GlobalVariable& global)
    {
        return !global.isConstant() && !global.isThreadLocal() &&
               !isSynchronizationPrimitiveType(global.getValueType());
    }

    bool shouldTrackSharedGlobal(const llvm::GlobalVariable& global,
                                 const ProgramDefinedGlobals* programDefined)
    {
        if (!canBeSharedState(global))
            return false;

        // An `extern` with no definition in sight designates nothing this analysis can reason
        // about. Once the whole program is known, the same declaration may name real storage.
        return !global.isDeclaration() || (programDefined != nullptr &&
                                           programDefined->contains(global.getGlobalIdentifier()));
    }

    bool designatesSynchronizationPrimitive(const llvm::Value& pointerOperand)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        resolveCopiedValue(pointerOperand, seen, &walk);
        return walk.touchesSyncPrimitive;
    }

    bool designatesRecursiveLockType(const llvm::Value& pointerOperand)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        resolveCopiedValue(pointerOperand, seen, &walk);
        return walk.touchesRecursiveLock;
    }

    const llvm::GlobalVariable* resolveBaseGlobal(const llvm::Value& value)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        return llvm::dyn_cast_or_null<llvm::GlobalVariable>(resolveCopiedValue(value, seen));
    }

    const llvm::Value* resolveBaseObject(const llvm::Value& value)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        const llvm::Value* base = resolveCopiedValue(value, seen);
        return llvm::isa_and_nonnull<llvm::GlobalVariable, llvm::Argument>(base) ? base : nullptr;
    }

    std::optional<std::string> canonicalGlobalId(const llvm::Value& value)
    {
        const llvm::GlobalVariable* global = resolveBaseGlobal(value);
        if (global == nullptr)
            return std::nullopt;

        return normalizeValueName(global->getName());
    }

    const llvm::GlobalVariable* globalOfStorageGroupId(const llvm::Module& module,
                                                       std::string_view handleGroupId)
    {
        constexpr std::string_view kGlobalPrefix = "global:";
        if (!handleGroupId.starts_with(kGlobalPrefix))
            return nullptr;

        // The id may carry an access path after the name; the object is the part before it.
        std::string_view name = handleGroupId.substr(kGlobalPrefix.size());
        const std::size_t end = name.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.$");
        if (end != std::string_view::npos)
            name = name.substr(0, end);

        if (name.empty())
            return nullptr;

        return module.getGlobalVariable(name, /*AllowInternal=*/true);
    }

    std::optional<RootBinding>
    resolveSharedObjectRoot(const llvm::Value& value, const llvm::DataLayout* layout,
                            std::uint64_t byteSize,
                            const std::unordered_set<std::string>& sharedObjectIds)
    {
        if (sharedObjectIds.empty())
            return std::nullopt;

        AccessPathWalk walk;
        walk.layout = layout;

        const llvm::Value* current = stripCastsKeepingIndexing(&value);
        while (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(current))
        {
            noteGepTypes(walk, *gep);
            accumulateGepOffset(walk, *gep);
            current = stripCastsKeepingIndexing(gep->getPointerOperand());
        }

        // The load is where the pointer was read, and its operand is the slot holding it. That
        // slot is what the spawn site named, so the walk stops here rather than chasing the
        // value to an allocation that has no name.
        const auto* load = llvm::dyn_cast<llvm::LoadInst>(current);
        if (load == nullptr || walk.touchesSyncPrimitive)
            return std::nullopt;

        const std::optional<std::string> slotId =
            canonicalStorageGroupId(*load->getPointerOperand());
        if (!slotId.has_value() || !sharedObjectIds.contains(*slotId))
            return std::nullopt;

        RootBinding binding = RootBinding::global(*slotId, walk.region(byteSize));
        binding.designated = walk.designatedRegion();
        return binding;
    }

    std::optional<RootBinding> resolveLocalStorageRoot(const llvm::Value& value,
                                                       const llvm::DataLayout* layout,
                                                       std::uint64_t byteSize)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = layout;
        walk.acceptsLocalStorage = true;
        const auto* storage =
            llvm::dyn_cast_or_null<llvm::AllocaInst>(resolveCopiedValue(value, seen, &walk));
        if (storage == nullptr || walk.touchesSyncPrimitive)
            return std::nullopt;

        std::string name = localObjectName(*storage);
        if (name.empty())
            return std::nullopt;

        RootBinding binding = RootBinding::global(std::move(name), walk.region(byteSize));
        binding.designated = walk.designatedRegion();
        return binding;
    }

    std::optional<RootBinding>
    resolveLocalObjectRoot(const llvm::Value& value, const llvm::DataLayout* layout,
                           std::uint64_t byteSize,
                           const std::unordered_set<std::string>& localObjectIds)
    {
        if (localObjectIds.empty())
            return std::nullopt;

        std::optional<RootBinding> binding = resolveLocalStorageRoot(value, layout, byteSize);
        if (!binding.has_value() || !localObjectIds.contains(binding->symbol))
            return std::nullopt;
        return binding;
    }

    std::optional<std::string>
    localObjectLockId(const llvm::Value& value, const llvm::DataLayout* layout,
                      const std::unordered_set<std::string>& localObjectIds)
    {
        if (localObjectIds.empty())
            return std::nullopt;

        // The lock itself is a synchronization object, which is exactly what is being named
        // here, so the walk is not stopped by it the way a data access is.
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = layout;
        walk.acceptsLocalStorage = true;
        const auto* storage =
            llvm::dyn_cast_or_null<llvm::AllocaInst>(resolveCopiedValue(value, seen, &walk));
        if (storage == nullptr)
            return std::nullopt;

        const std::string name = localObjectName(*storage);
        if (name.empty() || !localObjectIds.contains(name))
            return std::nullopt;

        return name + walk.region().suffix();
    }

    std::optional<std::string> objectFieldLockId(const llvm::Value& value,
                                                 const llvm::DataLayout* layout,
                                                 unsigned argumentIndex, const RootBinding& object)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = layout;
        const auto* argument =
            llvm::dyn_cast_or_null<llvm::Argument>(resolveCopiedValue(value, seen, &walk));
        if (argument == nullptr || argument->getArgNo() != argumentIndex)
            return std::nullopt;

        return lockIdAt(object, walk.region());
    }

    std::optional<std::string> parameterFieldLockId(const llvm::Value& value,
                                                    const llvm::DataLayout* layout)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = layout;
        const auto* argument =
            llvm::dyn_cast_or_null<llvm::Argument>(resolveCopiedValue(value, seen, &walk));
        if (argument == nullptr)
            return std::nullopt;

        return lockIdAt(RootBinding::argument(argument->getArgNo()), walk.region());
    }

    std::optional<ParameterLockPlace> parameterLockPlace(std::string_view lockId)
    {
        if (!lockId.starts_with(kParameterLockPrefix))
            return std::nullopt;

        std::string_view rest = lockId.substr(kParameterLockPrefix.size());
        const std::size_t digits = rest.find_first_not_of("0123456789");
        const std::string_view index = rest.substr(0, digits);
        if (index.empty())
            return std::nullopt;

        ParameterLockPlace result;
        result.argumentIndex = static_cast<unsigned>(std::stoul(std::string(index)));
        const std::string_view suffix =
            digits == std::string_view::npos ? std::string_view{} : rest.substr(digits);
        if (suffix == "[*]")
            result.place.hasKnownOffset = false;
        else if (suffix.starts_with("+"))
            result.place.byteOffset = std::stoll(std::string(suffix.substr(1)));
        else if (!suffix.empty())
            return std::nullopt;
        return result;
    }

    std::string lockIdAt(const RootBinding& object, const MemoryRegion& place)
    {
        const MemoryRegion position{
            .hasKnownOffset = object.region.hasKnownOffset && place.hasKnownOffset,
            .byteOffset = object.region.byteOffset + place.byteOffset,
        };
        if (object.kind == RootBindingKind::Argument)
        {
            return std::string(kParameterLockPrefix) + std::to_string(object.argumentIndex) +
                   position.suffix();
        }
        return object.symbol + position.suffix();
    }

    RootBinding lockIdRoot(std::string_view lockId)
    {
        if (const std::optional<ParameterLockPlace> place = parameterLockPlace(lockId);
            place.has_value())
        {
            return RootBinding::argument(place->argumentIndex, place->place);
        }

        MemoryRegion place;
        if (lockId.ends_with("[*]"))
        {
            place.hasKnownOffset = false;
            lockId.remove_suffix(std::string_view("[*]").size());
        }
        else if (const std::size_t plus = lockId.rfind('+'); plus != std::string_view::npos)
        {
            // Only a whole number after the sign is an offset; anything else is part of the name.
            const std::string_view offset = lockId.substr(plus + 1);
            std::int64_t byteOffset = 0;
            const auto [end, error] =
                std::from_chars(offset.data(), offset.data() + offset.size(), byteOffset);
            if (error == std::errc() && end == offset.data() + offset.size())
            {
                place.byteOffset = byteOffset;
                lockId = lockId.substr(0, plus);
            }
        }
        return RootBinding::global(std::string(lockId), place);
    }

    std::optional<std::string> parameterLockId(const llvm::Value& value)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        const auto* argument =
            llvm::dyn_cast_or_null<llvm::Argument>(resolveCopiedValue(value, seen, nullptr));
        if (argument == nullptr)
            return std::nullopt;

        return std::string(kParameterLockPrefix) + std::to_string(argument->getArgNo());
    }

    std::optional<std::string> canonicalLockId(const llvm::Value& value,
                                               const llvm::DataLayout* layout)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = layout;
        const auto* global =
            llvm::dyn_cast_or_null<llvm::GlobalVariable>(resolveCopiedValue(value, seen, &walk));
        if (global == nullptr)
            return std::nullopt;

        return normalizeValueName(global->getName()) + walk.region().suffix();
    }

    std::optional<std::string> canonicalStorageGroupId(const llvm::Value& value)
    {
        const llvm::Value* current = &value;
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        std::vector<std::string> pathFragments;

        auto withPath = [&pathFragments](std::string baseId) -> std::string
        {
            for (auto it = pathFragments.rbegin(); it != pathFragments.rend(); ++it)
                baseId += *it;
            return baseId;
        };

        while (current != nullptr)
        {
            if (!seen.insert(current).second)
                return std::nullopt;

            if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(current))
                return withPath("global:" + normalizeValueName(global->getName()));

            if (const auto* argument = llvm::dyn_cast<llvm::Argument>(current))
            {
                return withPath("arg:" + functionId(*argument->getParent()) + ":" +
                                std::to_string(argument->getArgNo()));
            }

            if (const auto* alloca = llvm::dyn_cast<llvm::AllocaInst>(current))
            {
                return withPath("stack:" + functionId(*alloca->getFunction()) + ":" +
                                allocaSlotId(*alloca));
            }

            if (const auto* gepInstruction = llvm::dyn_cast<llvm::GetElementPtrInst>(current))
            {
                pathFragments.push_back(printGepIndices(*gepInstruction));
                current = gepInstruction->getPointerOperand();
                continue;
            }

            if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(current))
            {
                pathFragments.push_back(printGepIndices(*gep));
                current = gep->getPointerOperand();
                continue;
            }

            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(current))
            {
                // Probe stored-pointer forwarding on a local copy of the visited set so a failed
                // probe does not poison the main traversal. This keeps the fallback path able to
                // resolve the load's storage slot itself, which is required for handles whose
                // value is produced by calls like pthread_create and later consumed by join/detach.
                llvm::SmallPtrSet<const llvm::Value*, 8> probeSeen = seen;
                if (const llvm::Value* copiedValue = followStoredPointerValue(*load, probeSeen))
                {
                    current = copiedValue;
                    continue;
                }

                current = load->getPointerOperand();
                continue;
            }

            const llvm::Value* stripped = current->stripPointerCastsAndAliases();
            if (stripped != current)
            {
                current = stripped;
                continue;
            }

            return std::nullopt;
        }

        return std::nullopt;
    }

    std::optional<VariablyIndexedPointer> variablyIndexedPointer(const llvm::Value& pointer,
                                                                 const llvm::DataLayout& layout)
    {
        VariablyIndexedPointer result;
        bool indexSeen = false;
        const llvm::Value* current = pointer.stripPointerCasts();
        // The walk starts from the last indexing step: until the variable index is met, every
        // offset moves the pointer inside its element; once it is met, every offset moves the
        // element's start.
        while (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(current))
        {
            std::int64_t beforeIndex = 0;
            std::int64_t afterIndex = 0;
            bool indexHere = false;
            for (auto step = llvm::gep_type_begin(gep); step != llvm::gep_type_end(gep); ++step)
            {
                std::int64_t offset = 0;
                if (llvm::StructType* structType = step.getStructTypeOrNull())
                {
                    const auto* field = llvm::cast<llvm::ConstantInt>(step.getOperand());
                    offset =
                        static_cast<std::int64_t>(layout.getStructLayout(structType)
                                                      ->getElementOffset(field->getZExtValue()));
                }
                else
                {
                    const llvm::TypeSize stride = step.getSequentialElementStride(layout);
                    if (stride.isScalable())
                        return std::nullopt;

                    const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(step.getOperand());
                    if (constant == nullptr)
                    {
                        if (indexSeen)
                            return std::nullopt;

                        const llvm::Value* index = step.getOperand();
                        while (const auto* extension = llvm::dyn_cast<llvm::CastInst>(index))
                        {
                            if (extension->getOpcode() != llvm::Instruction::SExt &&
                                extension->getOpcode() != llvm::Instruction::ZExt)
                                break;
                            index = extension->getOperand(0);
                        }
                        result.index = index;
                        result.elementSize = stride.getFixedValue();
                        indexSeen = indexHere = true;
                        continue;
                    }
                    offset = constant->getSExtValue() *
                             static_cast<std::int64_t>(stride.getFixedValue());
                }
                (indexHere ? afterIndex : beforeIndex) += offset;
            }

            if (indexHere)
            {
                result.position += afterIndex;
                result.elementStart += beforeIndex;
            }
            else if (indexSeen)
            {
                result.elementStart += beforeIndex;
            }
            else
            {
                result.position += beforeIndex;
            }
            current = gep->getPointerOperand()->stripPointerCasts();
        }

        if (!indexSeen)
            return std::nullopt;

        result.base = current;
        return result;
    }

    std::optional<RootBinding> resolveTrackedRoot(const llvm::Value& value,
                                                  const llvm::DataLayout* layout,
                                                  std::uint64_t byteSize,
                                                  const ProgramDefinedGlobals* programDefined)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = layout;
        const llvm::Value* root = resolveCopiedValue(value, seen, &walk);
        if (root == nullptr)
            return std::nullopt;

        // The runtime mutates lock and condition-variable objects under its own synchronization;
        // surfacing those mutations as shared-data conflicts reports the synchronization itself.
        if (walk.touchesSyncPrimitive)
            return std::nullopt;

        std::optional<RootBinding> binding;
        if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(root))
        {
            if (!shouldTrackSharedGlobal(*global, programDefined))
                return std::nullopt;

            binding =
                RootBinding::global(normalizeValueName(global->getName()), walk.region(byteSize));
        }
        else if (const auto* argument = llvm::dyn_cast<llvm::Argument>(root))
        {
            binding = RootBinding::argument(argument->getArgNo(), walk.region(byteSize));
        }

        if (binding.has_value())
        {
            binding->designated = walk.designatedRegion();
            if (walk.index.has_value() && walk.index->parameter.has_value())
                binding->index = walk.index;
        }
        return binding;
    }

    std::optional<SynchronizationPlace> resolveSynchronizationPlace(const llvm::Value& pointer,
                                                                    const llvm::DataLayout& layout)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = &layout;
        const auto* parameter =
            llvm::dyn_cast_or_null<llvm::Argument>(resolveCopiedValue(pointer, seen, &walk));
        if (parameter == nullptr)
            return std::nullopt;

        return SynchronizationPlace{
            .argumentIndex = parameter->getArgNo(),
            .region = walk.region(),
            .designated = walk.designatedRegion(),
            .designatesPrimitive = walk.designatedType != nullptr &&
                                   isSynchronizationPrimitiveType(walk.designatedType),
            .isParameterItself =
                !walk.designatedSize.has_value() && walk.hasKnownOffset && walk.byteOffset == 0,
        };
    }

    std::optional<LinearIndex> resolveLinearIndex(const llvm::Value& value)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        const llvm::Value* current = &value;
        while (current != nullptr && seen.insert(current).second)
        {
            // Only a value sign and zero extension both leave unchanged, whichever the callee
            // applies: through a pointer into an array, a negative index is a valid one. A
            // constant wider than an int64 names nothing the offsets can hold.
            if (const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(current))
            {
                if (constant->isNegative() || constant->getValue().getActiveBits() > 63)
                    return std::nullopt;
                return LinearIndex{.offset = static_cast<std::int64_t>(constant->getZExtValue())};
            }

            if (const auto* argument = llvm::dyn_cast<llvm::Argument>(current))
                return LinearIndex{.parameter = argument->getArgNo(), .scale = 1};

            if (llvm::isa<llvm::SExtInst, llvm::ZExtInst>(current))
            {
                current = llvm::cast<llvm::CastInst>(current)->getOperand(0);
                continue;
            }

            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(current))
            {
                current = followStoredPointerValue(*load, seen);
                continue;
            }

            return std::nullopt;
        }

        return std::nullopt;
    }

    std::optional<unsigned> integerSourceParameter(const llvm::Value& value)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        std::vector<const llvm::Value*> pending{&value};
        while (!pending.empty())
        {
            const llvm::Value* current = pending.back();
            pending.pop_back();
            if (current == nullptr || !current->getType()->isIntegerTy() ||
                !seen.insert(current).second)
            {
                continue;
            }

            if (const auto* argument = llvm::dyn_cast<llvm::Argument>(current))
                return argument->getArgNo();

            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(current))
            {
                pending.push_back(followStoredPointerValue(*load, seen));
            }
            else if (llvm::isa<llvm::BinaryOperator, llvm::CastInst>(current))
            {
                for (const llvm::Value* operand : llvm::cast<llvm::User>(current)->operand_values())
                    pending.push_back(operand);
            }
        }
        return std::nullopt;
    }

    std::optional<LinearIndex> substituteLinearIndex(const LinearIndex& outer,
                                                     const LinearIndex& inner)
    {
        if (outer.widened || inner.widened)
            return LinearIndex{.parameter = inner.parameter, .widened = true};

        LinearIndex result{.parameter = inner.parameter};
        std::int64_t shift = 0;
        if (llvm::MulOverflow(outer.scale, inner.scale, result.scale) ||
            llvm::MulOverflow(outer.scale, inner.offset, shift) ||
            llvm::AddOverflow(outer.offset, shift, result.offset))
        {
            return std::nullopt;
        }
        return result;
    }

    namespace
    {
        const llvm::Function* calledFunction(const llvm::CallBase& call)
        {
            return llvm::dyn_cast<llvm::Function>(
                call.getCalledOperand()->stripPointerCastsAndAliases());
        }

        /// Whether a pointer may have come from somewhere the module cannot see: an indirect
        /// call, or a call whose body is not in the module.
        ///
        /// Alias analysis reports may-alias for every pointer it cannot identify, so against a
        /// global the answer only says something when the pointer could have been handed in
        /// from outside. A pointer loaded out of a container the module itself built is
        /// unidentified too, yet it cannot reach a global; accepting the answer for it named
        /// whichever global the module happened to define.
        ///
        /// Calls to defined functions are followed through what they return: nothing was
        /// inlined at the level analysed, so an accessor is a call rather than the load it
        /// wraps. A callee returning one of its own parameters is read as the argument it was
        /// given. A parameter of the function being analysed is not opaque: what it holds is
        /// decided at its call sites, which is the argument binding's job, not this one's.
        bool pointerProvenanceIsOpaque(const llvm::Value& pointer,
                                       llvm::SmallPtrSetImpl<const llvm::Value*>& seen,
                                       const llvm::CallBase* boundCall)
        {
            const llvm::Value* object = llvm::getUnderlyingObject(&pointer);
            if (object == nullptr || !seen.insert(object).second)
                return false;

            if (const auto* argument = llvm::dyn_cast<llvm::Argument>(object))
            {
                const bool isBoundParameter = boundCall != nullptr &&
                                              argument->getParent() == calledFunction(*boundCall) &&
                                              argument->getArgNo() < boundCall->arg_size();
                if (!isBoundParameter)
                    return false;

                return pointerProvenanceIsOpaque(*boundCall->getArgOperand(argument->getArgNo()),
                                                 seen, nullptr);
            }

            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(object))
            {
                // A local pointer variable is whatever was stored into it. A load from any
                // other memory is a pointer the module wrote there itself.
                const auto* slot = llvm::dyn_cast<llvm::AllocaInst>(
                    llvm::getUnderlyingObject(load->getPointerOperand()));
                if (slot == nullptr)
                    return false;

                for (const llvm::User* user : slot->users())
                {
                    const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                    if (store == nullptr || store->getPointerOperand() != slot)
                        continue;
                    if (pointerProvenanceIsOpaque(*store->getValueOperand(), seen, boundCall))
                        return true;
                }
                return false;
            }

            if (const auto* phi = llvm::dyn_cast<llvm::PHINode>(object))
            {
                for (const llvm::Value* incoming : phi->incoming_values())
                    if (pointerProvenanceIsOpaque(*incoming, seen, boundCall))
                        return true;
                return false;
            }

            if (const auto* select = llvm::dyn_cast<llvm::SelectInst>(object))
            {
                return pointerProvenanceIsOpaque(*select->getTrueValue(), seen, boundCall) ||
                       pointerProvenanceIsOpaque(*select->getFalseValue(), seen, boundCall);
            }

            const auto* call = llvm::dyn_cast<llvm::CallBase>(object);
            if (call == nullptr)
                return false;

            const llvm::Function* callee = calledFunction(*call);
            if (callee == nullptr)
                return true;
            if (callee->isIntrinsic())
                return false;
            if (callee->isDeclaration())
                return true;

            for (const llvm::BasicBlock& block : *callee)
            {
                const auto* ret = llvm::dyn_cast<llvm::ReturnInst>(block.getTerminator());
                if (ret == nullptr || ret->getReturnValue() == nullptr)
                    continue;
                if (pointerProvenanceIsOpaque(*ret->getReturnValue(), seen, call))
                    return true;
            }
            return false;
        }
    } // namespace

    std::optional<AliasResolvedGlobal>
    resolveAliasGlobal(const llvm::Instruction& accessInstruction, llvm::AAResults& aaResults,
                       const std::vector<const llvm::GlobalVariable*>& candidateGlobals,
                       const ProgramDefinedGlobals* programDefined)
    {
        const std::optional<llvm::MemoryLocation> accessLocation =
            llvm::MemoryLocation::getOrNone(&accessInstruction);
        if (!accessLocation.has_value())
            return std::nullopt;

        std::optional<std::string> mustAliasSymbol;
        std::optional<std::string> mayAliasSymbol;
        const llvm::GlobalVariable* mustAliasGlobal = nullptr;
        const llvm::GlobalVariable* mayAliasGlobal = nullptr;
        bool hasConflictingMustAlias = false;
        bool hasAmbiguousMayAlias = false;

        for (const llvm::GlobalVariable* global : candidateGlobals)
        {
            if (global == nullptr || !shouldTrackSharedGlobal(*global, programDefined))
                continue;

            const llvm::AliasResult aliasResult =
                aaResults.alias(*accessLocation, llvm::MemoryLocation::getBeforeOrAfter(global));
            const std::optional<AliasProvenance> aliasProvenance =
                aliasProvenanceFromResult(aliasResult);
            if (!aliasProvenance.has_value())
                continue;

            const std::string symbol = normalizeValueName(global->getName());
            if (*aliasProvenance == AliasProvenance::MustAlias)
            {
                if (!mustAliasSymbol.has_value())
                {
                    mustAliasSymbol = symbol;
                    mustAliasGlobal = global;
                }
                else if (*mustAliasSymbol != symbol)
                    hasConflictingMustAlias = true;

                continue;
            }

            if (!mayAliasSymbol.has_value())
            {
                mayAliasSymbol = symbol;
                mayAliasGlobal = global;
            }
            else if (*mayAliasSymbol != symbol)
                hasAmbiguousMayAlias = true;
        }

        if (!hasConflictingMustAlias && mustAliasSymbol.has_value())
        {
            return AliasResolvedGlobal{
                .symbol = *mustAliasSymbol,
                .global = mustAliasGlobal,
                .aliasProvenance = AliasProvenance::MustAlias,
            };
        }

        if (!hasAmbiguousMayAlias && mayAliasSymbol.has_value())
        {
            // With a lone candidate the ambiguity check above cannot fail, so the may-alias
            // answer must be qualified by where the pointer came from.
            llvm::SmallPtrSet<const llvm::Value*, 8> seen;
            if (!pointerProvenanceIsOpaque(*accessLocation->Ptr, seen, nullptr))
                return std::nullopt;

            return AliasResolvedGlobal{
                .symbol = *mayAliasSymbol,
                .global = mayAliasGlobal,
                .aliasProvenance = AliasProvenance::MayAlias,
            };
        }

        return std::nullopt;
    }

    namespace
    {
        /// The function a pointer-to-member denotes, when it denotes one at all.
        ///
        /// The Itanium ABI represents `&Service::run` as a pair: the function address and the
        /// adjustment to apply to `this`. It is a struct, not a pointer, so the copy walk that
        /// resolves ordinary callables never reaches it — which is why a thread started from a
        /// member function had no entry at all.
        ///
        /// Only the plain case is accepted. A non-zero adjustment means multiple inheritance and
        /// the callee still depends on which base the object is viewed as; an odd first field
        /// encodes a vtable offset, and the target is then whatever the object turns out to be.
        /// Neither is a single function this analysis could name.
        const llvm::Function* memberFunctionBehind(const llvm::Value& value)
        {
            const auto* storage =
                llvm::dyn_cast<llvm::AllocaInst>(llvm::getUnderlyingObject(&value));
            if (storage == nullptr)
                return nullptr;

            for (const llvm::User* user : storage->users())
            {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store == nullptr || store->getPointerOperand() != storage)
                    continue;

                const auto* pair = llvm::dyn_cast<llvm::ConstantStruct>(store->getValueOperand());
                if (pair == nullptr || pair->getNumOperands() != 2)
                    continue;

                const auto* adjustment = llvm::dyn_cast<llvm::ConstantInt>(pair->getOperand(1));
                if (adjustment == nullptr || !adjustment->isZero())
                    continue;

                const auto* address = llvm::dyn_cast<llvm::ConstantExpr>(pair->getOperand(0));
                if (address == nullptr || address->getOpcode() != llvm::Instruction::PtrToInt)
                    continue;

                if (const auto* function =
                        llvm::dyn_cast<llvm::Function>(address->getOperand(0)->stripPointerCasts()))
                {
                    return function;
                }
            }

            return nullptr;
        }
    } // namespace

    std::optional<FunctionBinding> resolveFunctionBinding(const llvm::Value& value)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        if (const llvm::Value* root = resolveCopiedValue(value, seen); root != nullptr)
        {
            if (const auto* function = llvm::dyn_cast<llvm::Function>(root))
                return FunctionBinding{.function = function};

            if (const auto* argument = llvm::dyn_cast<llvm::Argument>(root))
                return FunctionBinding{.argumentIndex = argument->getArgNo()};
        }

        // The copy walk resolves pointers, and a pointer-to-member is a struct: it never
        // reaches one, so this is tried after rather than instead.
        if (const llvm::Function* member = memberFunctionBehind(value))
            return FunctionBinding{.function = member};

        return std::nullopt;
    }

    const llvm::Function* resolveFunctionValue(const llvm::Value& value)
    {
        const std::optional<FunctionBinding> binding = resolveFunctionBinding(value);
        if (!binding.has_value())
            return nullptr;

        return binding->function;
    }

    std::string functionId(const llvm::Function& function)
    {
        return normalizeValueName(function.getName());
    }

    std::optional<DemangledName> demangleFunction(std::string_view mangled)
    {
        // The demangler keeps pointers into its input, so the input must outlive it.
        const std::string input(mangled);
        llvm::ItaniumPartialDemangler demangler;
        if (demangler.partialDemangle(input.c_str()) || !demangler.isFunction())
            return std::nullopt;

        std::size_t size = 0;
        char* context = demangler.getFunctionDeclContextName(nullptr, &size);
        char* base = demangler.getFunctionBaseName(nullptr, &size);
        std::optional<DemangledName> name;
        if (context != nullptr && base != nullptr)
        {
            // libc++ tags its members with the ABI version (`store[abi:ne200100]`).
            std::string baseName = base;
            baseName = baseName.substr(0, baseName.find("[abi:"));
            const bool constructor = demangler.isCtorOrDtor() && !baseName.starts_with('~');
            name = DemangledName{
                .context = context, .base = std::move(baseName), .constructor = constructor};
        }
        std::free(context);
        std::free(base);
        return name;
    }

    std::string functionDisplayName(const llvm::Function& function)
    {
        if (const llvm::DISubprogram* subprogram = function.getSubprogram())
        {
            if (!subprogram->getName().empty())
                return subprogram->getName().str();
        }

        return functionId(function);
    }

    ResolvedSourceLocations resolveSourceLocations(const llvm::Instruction& instruction)
    {
        const std::string fallbackFunction = functionDisplayName(*instruction.getFunction());
        ResolvedSourceLocations locations;
        locations.loweredLocation.function = fallbackFunction;
        locations.userLocation.function = fallbackFunction;

        const llvm::DebugLoc debugLocation = instruction.getDebugLoc();
        if (!debugLocation)
            return locations;

        locations.loweredLocation =
            sourceLocationFromDebugLocation(*debugLocation, fallbackFunction);
        locations.userLocation = locations.loweredLocation;

        const llvm::DILocation* outermostInlineLocation = debugLocation.get();
        while (outermostInlineLocation != nullptr &&
               outermostInlineLocation->getInlinedAt() != nullptr)
            outermostInlineLocation = outermostInlineLocation->getInlinedAt();

        if (outermostInlineLocation != nullptr)
        {
            const SourceLocation candidate =
                sourceLocationFromDebugLocation(*outermostInlineLocation, fallbackFunction);
            if (candidate.line != 0 || candidate.column != 0 || !candidate.file.empty())
                locations.userLocation = candidate;
        }

        return locations;
    }

    SourceLocation makeSourceLocation(const llvm::Instruction& instruction)
    {
        return resolveSourceLocations(instruction).loweredLocation;
    }

    std::optional<unsigned> countedRounds(const llvm::Loop& loop,
                                          const llvm::DominatorTree& dominators)
    {
        constexpr unsigned kMaxCountedRounds = 64;
        const llvm::BasicBlock* header = loop.getHeader();
        const llvm::BasicBlock* latch = loop.getLoopLatch();
        const auto* branch = llvm::dyn_cast<llvm::BranchInst>(header->getTerminator());
        if (latch == nullptr || branch == nullptr || !branch->isConditional())
            return std::nullopt;
        // Which way the header's test goes to stay in the loop.
        const bool staysWhenTrue = loop.contains(branch->getSuccessor(0));
        if (staysWhenTrue == loop.contains(branch->getSuccessor(1)))
            return std::nullopt;
        const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(branch->getCondition());
        const auto* read =
            compare != nullptr ? llvm::dyn_cast<llvm::LoadInst>(compare->getOperand(0)) : nullptr;
        const auto* bound = compare != nullptr
                                ? llvm::dyn_cast<llvm::ConstantInt>(compare->getOperand(1))
                                : nullptr;
        const auto* counter =
            read != nullptr ? llvm::dyn_cast<llvm::AllocaInst>(read->getPointerOperand()) : nullptr;
        if (counter == nullptr || bound == nullptr || !read->isSimple())
            return std::nullopt;
        const llvm::ConstantInt* initial = nullptr;
        const llvm::ConstantInt* step = nullptr;
        for (const llvm::User* user : counter->users())
        {
            if (llvm::isa<llvm::LoadInst>(user) || llvm::isa<llvm::DbgInfoIntrinsic>(user))
                continue;
            const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
            if (store == nullptr || store->getPointerOperand() != counter || !store->isSimple())
                return std::nullopt;
            if (!loop.contains(store))
            {
                if (initial != nullptr || !dominators.dominates(store->getParent(), header))
                    return std::nullopt;
                initial = llvm::dyn_cast<llvm::ConstantInt>(store->getValueOperand());
                if (initial == nullptr)
                    return std::nullopt;
                continue;
            }
            const auto* sum = llvm::dyn_cast<llvm::BinaryOperator>(store->getValueOperand());
            if (step != nullptr || store->getParent() != latch || sum == nullptr ||
                sum->getOpcode() != llvm::Instruction::Add)
                return std::nullopt;
            const auto* previous = llvm::dyn_cast<llvm::LoadInst>(sum->getOperand(0));
            step = llvm::dyn_cast<llvm::ConstantInt>(sum->getOperand(1));
            if (previous == nullptr || previous->getPointerOperand() != counter ||
                step == nullptr || !step->getValue().isStrictlyPositive())
                return std::nullopt;
        }
        if (initial == nullptr || step == nullptr || initial->getType() != bound->getType() ||
            step->getType() != bound->getType())
            return std::nullopt;
        llvm::APInt value = initial->getValue();
        for (unsigned rounds = 0; rounds <= kMaxCountedRounds; ++rounds)
        {
            if (llvm::ICmpInst::compare(value, bound->getValue(), compare->getPredicate()) !=
                staysWhenTrue)
                return rounds;
            bool overflow = false;
            value = compare->isSigned() ? value.sadd_ov(step->getValue(), overflow)
                                        : value.uadd_ov(step->getValue(), overflow);
            if (overflow)
                return std::nullopt;
        }
        return std::nullopt;
    }
} // namespace ctrace::concurrency::internal::analysis
