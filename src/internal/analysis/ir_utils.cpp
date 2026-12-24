// SPDX-License-Identifier: Apache-2.0
#include "ir_utils.hpp"

#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>

#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/Analysis/AliasAnalysis.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ConstantFolding.h>
#include <llvm/Analysis/MemoryLocation.h>
#include <llvm/IR/CFG.h>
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
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Support/raw_ostream.h>

#include <array>
#include <charconv>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <map>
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
            /// Whether that displacement counts every index: a variable one in a step further out,
            /// past the designated object, leaves it known.
            bool designatedPlaceIsKnown = false;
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
        void settleDesignatedObject(AccessPathWalk& walk, llvm::Type* type,
                                    bool stepIsConstant = true)
        {
            walk.designatedPlaceIsKnown = walk.hasKnownOffset && stepIsConstant;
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
            bool runIsConstant = true;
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
                        runIsConstant = true;
                    }

                    // A variable index already makes the offset, and so the region, unknown.
                    const auto* index = llvm::dyn_cast<llvm::ConstantInt>(step.getOperand());
                    runIsConstant = runIsConstant && index != nullptr;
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
                settleDesignatedObject(walk, runArray, runIsConstant);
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

    std::optional<DesignatedObject> designatedObject(const llvm::Value& pointer,
                                                     const llvm::DataLayout& layout)
    {
        llvm::SmallPtrSet<const llvm::Value*, 8> seen;
        AccessPathWalk walk;
        walk.layout = &layout;
        // The steps name the object whether or not the walk finds the root they start from.
        static_cast<void>(resolveCopiedValue(pointer, seen, &walk));
        if (!walk.designatedPlaceIsKnown || walk.designatedSize.value_or(0) == 0)
            return std::nullopt;
        return DesignatedObject{.begin = -walk.designatedDisplacement,
                                .bytes = *walk.designatedSize};
    }

    std::optional<DesignatedObject> partHanded(const llvm::CallBase& call, unsigned operand,
                                               const llvm::DataLayout& layout)
    {
        const std::uint64_t bytes = call.getParamDereferenceableBytes(operand);
        return bytes != 0 ? DesignatedObject{.begin = 0, .bytes = bytes}
                          : designatedObject(*call.getArgOperand(operand), layout);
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

    std::vector<std::string> splitList(std::string_view text)
    {
        std::vector<std::string> parts;
        unsigned depth = 0;
        std::string part;
        for (const char letter : text)
        {
            if (depth == 0 && (letter == ',' || letter == ')' || letter == '>'))
            {
                if (!part.empty())
                    parts.push_back(std::move(part));
                part.clear();
                if (letter != ',')
                    break;
                continue;
            }
            depth += llvm::StringRef("<([{").contains(letter);
            depth -= llvm::StringRef(">)]}").contains(letter);
            if (letter != ' ' || !part.empty())
                part += letter;
        }
        return parts;
    }

    namespace
    {
        /// `type` with the parameters of a constrained template, which its name leaves as T, T0,
        /// T1, replaced by the arguments `given` to it.
        std::string withArguments(const std::string& type, const std::vector<std::string>& given)
        {
            const auto inWord = [](char letter)
            { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_'; };
            std::string told;
            for (std::size_t at = 0; at < type.size();)
            {
                const std::size_t start = at;
                while (at < type.size() && inWord(type[at]))
                    ++at;
                const std::string word = type.substr(start, at - start);
                std::size_t rank = 0;
                if (word == "T" ||
                    (word.starts_with('T') &&
                     !llvm::StringRef(word).drop_front().getAsInteger(10, rank) && ++rank != 0))
                    told += rank < given.size() ? given[rank] : word;
                else
                    told += word;
                if (at < type.size() && at == start)
                    told += type[at++];
            }
            // A reference to a reference is the one it is given.
            for (const llvm::StringRef twice : {"&&&", "& &&"})
                if (llvm::StringRef(told).ends_with(twice))
                    told.resize(told.size() - twice.size() + 1);
            return told;
        }
    } // namespace

    std::string readableName(std::string_view mangled)
    {
        static constexpr std::string_view kReplaced = "_SUBSTPACK_";
        static constexpr std::string_view kSizeOf = "sZT";
        std::string name(mangled);
        // A class stands for the pack, so that the types named after it keep their numbers.
        for (std::size_t at = name.find(kReplaced); at != std::string::npos;
             at = name.find(kReplaced, at))
            name.replace(at, kReplaced.size(), "4pack");
        // The size of a pack of an alias names it by a number the function may not have.
        for (std::size_t at = name.find(kSizeOf); at != std::string::npos;
             at = name.find(kSizeOf, at))
        {
            at += kSizeOf.size();
            name.erase(at, name.find_first_not_of("0123456789", at) - at);
        }
        return name;
    }

    std::optional<DemangledName> demangleFunction(std::string_view mangled)
    {
        // The demangler keeps pointers into its input, so the input must outlive it.
        const std::string input = readableName(mangled);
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
        char* parameters = demangler.getFunctionParameters(nullptr, &size);
        if (name.has_value() && parameters != nullptr)
            name->parameters = splitList(std::string_view(parameters).substr(1));
        std::free(parameters);
        char* whole = demangler.getFunctionName(nullptr, &size);
        if (name.has_value() && whole != nullptr)
        {
            // The arguments of the template follow its own name.
            const std::string_view after = std::string_view(whole).substr(
                name->context.empty() ? 0 : name->context.size() + 2);
            const std::size_t open = after.find('<', name->base.starts_with("operator<") ? 10 : 0);
            if (open != std::string_view::npos)
                for (std::string& type : name->parameters)
                    type = withArguments(type, splitList(after.substr(open + 1)));
        }
        std::free(whole);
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

    namespace
    {
        /// The one store a local slot `load` reads receives, when it dominates the load and the
        /// slot is otherwise only read: the load gives back what was stored, as -O0 spills do, or
        /// its bytes when it reads another type. Null otherwise.
        const llvm::StoreInst* soleStoreBefore(const llvm::LoadInst& load,
                                               const llvm::DominatorTree& dominators)
        {
            const auto* slot = llvm::dyn_cast<llvm::AllocaInst>(load.getPointerOperand());
            if (slot == nullptr)
                return nullptr;
            const llvm::StoreInst* only = nullptr;
            for (const llvm::User* user : slot->users())
            {
                if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
                {
                    if (store->getPointerOperand() != slot || only != nullptr)
                        return nullptr;
                    only = store;
                }
                else if (!llvm::isa<llvm::LoadInst>(user) &&
                         !llvm::isa<llvm::DbgInfoIntrinsic>(user))
                    return nullptr;
            }
            if (only == nullptr || !dominators.dominates(only, &load))
                return nullptr;
            return only;
        }

        /// Adds `cast` below the conversions of `operand`, as one with those above it that a single
        /// conversion replaces: a value widened then narrowed back goes through none.
        void convert(InvariantOperand& operand, const llvm::CastInst& cast)
        {
            unsigned opcode = cast.getOpcode();
            llvm::Type* type = cast.getType();
            while (!operand.conversions.empty() &&
                   llvm::Instruction::isCast(operand.conversions.back().first))
            {
                const auto [next, given] = operand.conversions.back();
                const unsigned both = llvm::CastInst::isEliminableCastPair(
                    static_cast<llvm::Instruction::CastOps>(opcode),
                    static_cast<llvm::Instruction::CastOps>(next), cast.getSrcTy(), type, given,
                    nullptr, nullptr, nullptr);
                if (both == 0)
                    break;
                opcode = both;
                type = given;
                operand.conversions.pop_back();
            }
            if (opcode != llvm::Instruction::BitCast || type != cast.getSrcTy())
                operand.conversions.emplace_back(opcode, type);
        }

        /// What a condition operand stands for through -O0 spills, as `soleStoreBefore` reads
        /// them back, and conversions. Nothing when that value may differ between two evaluations:
        /// an instruction inside a cycle, `goto`-built ones included.
        std::optional<InvariantOperand> invariantOperand(const llvm::Value* value,
                                                         const llvm::DominatorTree& dominators,
                                                         const llvm::CycleInfo& cycles)
        {
            InvariantOperand operand;
            for (unsigned steps = 0; steps < 8; ++steps)
            {
                if (const auto* cast = llvm::dyn_cast<llvm::CastInst>(value))
                {
                    convert(operand, *cast);
                    value = cast->getOperand(0);
                    continue;
                }
                const auto* load = llvm::dyn_cast<llvm::LoadInst>(value);
                if (load == nullptr)
                    break;
                const llvm::StoreInst* only = soleStoreBefore(*load, dominators);
                if (only == nullptr)
                    return std::nullopt;
                value = only->getValueOperand();
                if (value->getType() != load->getType())
                    operand.conversions.emplace_back(llvm::Instruction::Load, load->getType());
            }
            operand.value = value;
            if (llvm::isa<llvm::Constant>(value) || llvm::isa<llvm::Argument>(value))
                return operand;
            const auto* instruction = llvm::dyn_cast<llvm::Instruction>(value);
            if (instruction == nullptr || cycles.getCycle(instruction->getParent()) != nullptr ||
                llvm::isa<llvm::LoadInst>(instruction) || llvm::isa<llvm::PHINode>(instruction))
                return std::nullopt;
            return operand;
        }
    } // namespace

    std::optional<InvariantCondition> invariantCondition(const llvm::BranchInst& branch,
                                                         const llvm::DominatorTree& dominators,
                                                         const llvm::CycleInfo& cycles)
    {
        if (!branch.isConditional())
            return std::nullopt;
        const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(branch.getCondition());
        if (compare == nullptr)
        {
            std::optional<InvariantOperand> tested =
                invariantOperand(branch.getCondition(), dominators, cycles);
            if (!tested.has_value())
                return std::nullopt;
            return InvariantCondition{llvm::CmpInst::BAD_ICMP_PREDICATE, std::move(*tested), {}};
        }
        std::optional<InvariantOperand> lhs =
            invariantOperand(compare->getOperand(0), dominators, cycles);
        std::optional<InvariantOperand> rhs =
            invariantOperand(compare->getOperand(1), dominators, cycles);
        if (!lhs.has_value() || !rhs.has_value())
            return std::nullopt;
        return InvariantCondition{compare->getPredicate(), std::move(*lhs), std::move(*rhs)};
    }

    const llvm::Constant* constantInCall(const llvm::Value& value, const llvm::CallBase* call,
                                         const llvm::DominatorTree& dominators,
                                         const llvm::DataLayout& layout, unsigned depth)
    {
        constexpr unsigned kMaxSteps = 8;
        if (depth > kMaxSteps || llvm::isa<llvm::UndefValue>(value))
            return nullptr;
        if (const auto* constant = llvm::dyn_cast<llvm::Constant>(&value))
            return constant;
        if (const auto* parameter = llvm::dyn_cast<llvm::Argument>(&value))
        {
            const llvm::Value* passed = call != nullptr && parameter->getArgNo() < call->arg_size()
                                            ? call->getArgOperand(parameter->getArgNo())
                                            : nullptr;
            // A `byval` parameter is the address of a copy, not the one passed.
            return passed != nullptr && passed->getType() == parameter->getType() &&
                           !parameter->hasByValAttr() && !llvm::isa<llvm::UndefValue>(passed)
                       ? llvm::dyn_cast<llvm::Constant>(passed)
                       : nullptr;
        }
        if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(&value))
        {
            const llvm::StoreInst* only =
                load->isSimple() ? soleStoreBefore(*load, dominators) : nullptr;
            if (only == nullptr || only->getValueOperand()->getType() != load->getType())
                return nullptr;
            return constantInCall(*only->getValueOperand(), call, dominators, layout, depth + 1);
        }
        if (const auto* cast = llvm::dyn_cast<llvm::CastInst>(&value))
        {
            const llvm::Constant* operand =
                constantInCall(*cast->getOperand(0), call, dominators, layout, depth + 1);
            return operand != nullptr
                       ? llvm::ConstantFoldCastOperand(cast->getOpcode(),
                                                       const_cast<llvm::Constant*>(operand),
                                                       cast->getType(), layout)
                       : nullptr;
        }
        if (const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(&value))
        {
            const llvm::Constant* lhs =
                constantInCall(*compare->getOperand(0), call, dominators, layout, depth + 1);
            const llvm::Constant* rhs =
                lhs != nullptr
                    ? constantInCall(*compare->getOperand(1), call, dominators, layout, depth + 1)
                    : nullptr;
            return rhs != nullptr ? llvm::ConstantFoldCompareInstOperands(
                                        compare->getPredicate(), const_cast<llvm::Constant*>(lhs),
                                        const_cast<llvm::Constant*>(rhs), layout)
                                  : nullptr;
        }
        return nullptr;
    }

    namespace
    {
        /// A run of a function, as far as the ways its branches take go: a branch whose condition
        /// what `call` passes decides goes that way, one whose invariant condition the run is
        /// assumed to hold or not the way that takes, any other either way. `reached` holds the
        /// blocks a way from the entry reaches.
        struct RunCase
        {
            /// The call whose values the run takes, or none when they are not known.
            const llvm::CallBase* call = nullptr;
            const llvm::DominatorTree* dominators = nullptr;
            llvm::DenseMap<const llvm::BasicBlock*, const llvm::BasicBlock*> taken;
            llvm::SmallPtrSet<const llvm::BasicBlock*, 32> reached;

            /// Whether the run may go from `from` to `to`, one of its successors.
            [[nodiscard]] bool takes(const llvm::BasicBlock* from, const llvm::BasicBlock* to) const
            {
                if (!reached.contains(from))
                    return false;
                const auto way = taken.find(from);
                return way == taken.end() || way->second == to;
            }

            /// The value `value` has throughout the run: a constant, or what `call`, when known,
            /// decides.
            [[nodiscard]] std::optional<llvm::APInt> valueOf(const llvm::Value& value) const
            {
                if (const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(&value))
                    return constant->getValue();
                const auto* decided = llvm::dyn_cast_or_null<llvm::ConstantInt>(constantInCall(
                    value, call, *dominators, dominators->getRoot()->getDataLayout()));
                return decided != nullptr ? std::optional(decided->getValue()) : std::nullopt;
            }
        };

        /// Whether a way of `run` from `from` reaches `to` within `cycle`, passing `avoid`
        /// nowhere.
        bool reachesWithin(const llvm::BasicBlock* from, const llvm::BasicBlock* to,
                           const llvm::Cycle& cycle, const llvm::BasicBlock* avoid,
                           const RunCase& run)
        {
            std::vector<const llvm::BasicBlock*> pending{from};
            llvm::SmallPtrSet<const llvm::BasicBlock*, 16> seen{from};
            while (!pending.empty())
            {
                const llvm::BasicBlock* block = pending.back();
                pending.pop_back();
                if (block == to)
                    return true;
                for (const llvm::BasicBlock* next : llvm::successors(block))
                    if (next != avoid && cycle.contains(next) && run.takes(block, next) &&
                        seen.insert(next).second)
                        pending.push_back(next);
            }
            return false;
        }

        /// Whether a way of `run` within `cycle` comes back to `block` but not through `test`,
        /// or at all when `test` is null.
        bool onCycleAvoiding(const llvm::BasicBlock& block, const llvm::BasicBlock* test,
                             const llvm::Cycle& cycle, const RunCase& run)
        {
            return llvm::any_of(llvm::successors(&block),
                                [&](const llvm::BasicBlock* next)
                                {
                                    return next != test && cycle.contains(next) &&
                                           run.takes(&block, next) &&
                                           reachesWithin(next, &block, cycle, test, run);
                                });
        }

        /// The entries of `cycle` a way of `run` from outside it enters by.
        llvm::SmallVector<const llvm::BasicBlock*, 4> enteredBy(const llvm::Cycle& cycle,
                                                                const RunCase& run)
        {
            llvm::SmallVector<const llvm::BasicBlock*, 4> entries;
            for (const llvm::BasicBlock* entry : cycle.getEntries())
                if (llvm::any_of(llvm::predecessors(entry), [&](const llvm::BasicBlock* from)
                                 { return !cycle.contains(from) && run.takes(from, entry); }))
                    entries.push_back(entry);
            return entries;
        }

        /// The value `value` is an integer conversion of, through any number of them.
        const llvm::Value* unconverted(const llvm::Value* value)
        {
            while (llvm::isa<llvm::TruncInst, llvm::ZExtInst, llvm::SExtInst>(value))
                value = llvm::cast<llvm::CastInst>(value)->getOperand(0);
            return value;
        }

        /// What `value` holds when `unconverted(&value)` holds `given`.
        llvm::APInt converted(const llvm::Value& value, const llvm::APInt& given)
        {
            if (unconverted(&value) == &value)
                return given;
            const auto& cast = llvm::cast<llvm::CastInst>(value);
            const llvm::APInt operand = converted(*cast.getOperand(0), given);
            const unsigned bits = cast.getType()->getIntegerBitWidth();
            return llvm::isa<llvm::TruncInst>(cast)  ? operand.trunc(bits)
                   : llvm::isa<llvm::ZExtInst>(cast) ? operand.zext(bits)
                                                     : operand.sext(bits);
        }

        /// The counter the branch ending `test` compares with a value `run` fixes to stay among
        /// the blocks `inside` tells, as -O0 lowers a counted loop: a local the test reads or
        /// raises itself, stored constants outside those blocks, one of them in a block dominating
        /// `entries`, where they are entered, and in one block among them its sum with a positive
        /// constant, read in that block; nothing else writes it nor takes its address. The value
        /// compared, the one raised and the sum stored may each be an integer conversion.
        struct CountedTest
        {
            const llvm::Value* compared = nullptr;
            llvm::CmpInst::Predicate predicate = llvm::CmpInst::BAD_ICMP_PREDICATE;
            llvm::APInt bound;
            bool staysWhenTrue = false;
            /// The read of the counter compared; null when the test compares the sum it stores.
            const llvm::LoadInst* read = nullptr;
            const llvm::BinaryOperator* sum = nullptr;
            const llvm::StoreInst* step = nullptr;
            /// The stores of the counter's constants, outside the blocks.
            std::vector<const llvm::StoreInst*> resets;
        };

        std::optional<CountedTest>
        countedTest(const llvm::BasicBlock& test,
                    llvm::function_ref<bool(const llvm::BasicBlock*)> inside,
                    llvm::ArrayRef<const llvm::BasicBlock*> entries,
                    const llvm::DominatorTree& dominators, const RunCase& run)
        {
            const auto* branch = llvm::dyn_cast<llvm::BranchInst>(test.getTerminator());
            if (branch == nullptr || !branch->isConditional())
                return std::nullopt;
            CountedTest counted;
            // Which way the test goes to stay.
            counted.staysWhenTrue = inside(branch->getSuccessor(0));
            if (counted.staysWhenTrue == inside(branch->getSuccessor(1)))
                return std::nullopt;
            const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(branch->getCondition());
            if (compare == nullptr)
                return std::nullopt;
            // The bound stands on either side.
            counted.compared = compare->getOperand(0);
            counted.predicate = compare->getPredicate();
            std::optional<llvm::APInt> bound = run.valueOf(*compare->getOperand(1));
            if (!bound.has_value())
            {
                counted.compared = compare->getOperand(1);
                counted.predicate = compare->getSwappedPredicate();
                bound = run.valueOf(*compare->getOperand(0));
            }
            // `++i < n` compares the sum it stores, not a read of it.
            const llvm::Value* compared = unconverted(counted.compared);
            const auto* comparedSum = llvm::dyn_cast<llvm::BinaryOperator>(compared);
            const auto* read = llvm::dyn_cast<llvm::LoadInst>(
                comparedSum != nullptr ? unconverted(comparedSum->getOperand(0)) : compared);
            const auto* counter = read != nullptr
                                      ? llvm::dyn_cast<llvm::AllocaInst>(read->getPointerOperand())
                                      : nullptr;
            if (counter == nullptr || !bound.has_value() || !read->isSimple() ||
                read->getParent() != &test)
                return std::nullopt;
            counted.bound = *bound;
            counted.read = comparedSum == nullptr ? read : nullptr;
            const llvm::Type* countedType = read->getType();
            bool set = false;
            for (const llvm::User* user : counter->users())
            {
                if (llvm::isa<llvm::LoadInst>(user) || llvm::isa<llvm::DbgInfoIntrinsic>(user))
                    continue;
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (store == nullptr || store->getPointerOperand() != counter || !store->isSimple())
                    return std::nullopt;
                if (!inside(store->getParent()))
                {
                    const auto* value = llvm::dyn_cast<llvm::ConstantInt>(store->getValueOperand());
                    if (value == nullptr || value->getType() != countedType)
                        return std::nullopt;
                    set = set ||
                          llvm::all_of(entries, [&](const llvm::BasicBlock* entry)
                                       { return dominators.dominates(store->getParent(), entry); });
                    counted.resets.push_back(store);
                    continue;
                }
                const auto* sum =
                    llvm::dyn_cast<llvm::BinaryOperator>(unconverted(store->getValueOperand()));
                if (counted.step != nullptr || sum == nullptr ||
                    sum->getOpcode() != llvm::Instruction::Add ||
                    store->getValueOperand()->getType() != countedType)
                    return std::nullopt;
                // Read in the store's block, the value raised is the counter's at each store: no
                // write of the counter comes between, the store being its only one in the blocks.
                const auto* previous =
                    llvm::dyn_cast<llvm::LoadInst>(unconverted(sum->getOperand(0)));
                const auto* raise = llvm::dyn_cast<llvm::ConstantInt>(sum->getOperand(1));
                if (previous == nullptr || previous->getPointerOperand() != counter ||
                    previous->getType() != countedType ||
                    previous->getParent() != store->getParent() || raise == nullptr ||
                    !raise->getValue().isStrictlyPositive())
                    return std::nullopt;
                counted.step = store;
                counted.sum = sum;
            }
            if (!set || counted.step == nullptr ||
                (comparedSum != nullptr && comparedSum != counted.sum))
                return std::nullopt;
            return counted;
        }

        /// How many times in a row the test of `counted` stays at most when its first test finds
        /// one of the counter's constants raised `raisedBefore` times, once at least when it
        /// compares the sum, each later test finding it raised once more. The counter wraps as the
        /// addition does. Nothing past a few dozen stays.
        std::optional<unsigned> staysFrom(const CountedTest& counted, unsigned raisedBefore)
        {
            constexpr unsigned kMaxCountedRounds = 64;
            const llvm::APInt& raise =
                llvm::cast<llvm::ConstantInt>(counted.sum->getOperand(1))->getValue();
            unsigned most = 0;
            for (const llvm::StoreInst* reset : counted.resets)
            {
                llvm::APInt value =
                    llvm::cast<llvm::ConstantInt>(reset->getValueOperand())->getValue();
                llvm::APInt sum = value;
                const auto raiseOnce = [&]
                {
                    sum = converted(*counted.sum->getOperand(0), value) + raise;
                    value = converted(*counted.step->getValueOperand(), sum);
                };
                for (unsigned raised = 0; raised < raisedBefore; ++raised)
                    raiseOnce();
                unsigned stays = 0;
                while (llvm::ICmpInst::compare(
                           converted(*counted.compared, counted.read != nullptr ? value : sum),
                           counted.bound, counted.predicate) == counted.staysWhenTrue)
                {
                    if (++stays > kMaxCountedRounds)
                        return std::nullopt;
                    raiseOnce();
                }
                most = std::max(most, stays);
            }
            return most;
        }

        /// The runs a block makes at most each time `cycle`, the innermost cycle holding it, is
        /// entered, with the test bounding them and the stores of the counter's constants.
        /// `leftAsRead`, the counter rises only past a stay: it never passes the first value the
        /// test leaves on, so an entering stays no more than past the constant last stored, and
        /// one through the test leaves the counter with that value. `stays` bounds the stays past
        /// each constant stored, and `first` tells whether the block may run before the first
        /// test of an entering.
        struct Repeat
        {
            unsigned runs = 0;
            const llvm::BasicBlock* test = nullptr;
            std::vector<const llvm::StoreInst*> resets;
            bool leftAsRead = false;
            unsigned stays = 0;
            bool first = false;
        };

        std::optional<Repeat> runsPerEntering(const llvm::BasicBlock& block,
                                              const llvm::Cycle& cycle,
                                              const llvm::DominatorTree& dominators,
                                              const RunCase& run)
        {
            // A loop, entered at its header, or a cycle `goto` builds with several entries. A test
            // every cycle through the block passes bounds its runs: each run past the first
            // follows a stay, and the first precedes every stay when the entry reaches the block
            // before the test. The counter rises once between two tests, and at most once before
            // the first, as the entry decides. Only ways the run may take count.
            const llvm::SmallVector<const llvm::BasicBlock*, 4> entries = enteredBy(cycle, run);
            std::optional<Repeat> fewest;
            for (const llvm::BasicBlock* test : cycle.blocks())
            {
                const std::optional<CountedTest> counted = countedTest(
                    *test, [&](const llvm::BasicBlock* inner) { return cycle.contains(inner); },
                    entries, dominators, run);
                if (!counted.has_value() || onCycleAvoiding(block, test, cycle, run))
                    continue;
                const llvm::BasicBlock* step = counted->step->getParent();
                // The counter rises in the test, before or past its read, or once on every way
                // from the test back to it.
                const unsigned raisedInTest =
                    step == test &&
                            (counted->read == nullptr || counted->step->comesBefore(counted->read))
                        ? 1U
                        : 0U;
                if (step != test && (onCycleAvoiding(*step, test, cycle, run) ||
                                     llvm::any_of(llvm::successors(test),
                                                  [&](const llvm::BasicBlock* next)
                                                  {
                                                      return next != step && cycle.contains(next) &&
                                                             run.takes(test, next) &&
                                                             reachesWithin(next, test, cycle, step,
                                                                           run);
                                                  })))
                    continue;
                std::optional<unsigned> most = 0;
                bool raisedFirst = false;
                bool anyFirst = false;
                for (const llvm::BasicBlock* entry : entries)
                {
                    const bool atTest = entry == test;
                    const bool raised =
                        !atTest && step != test && reachesWithin(entry, step, cycle, test, run);
                    const bool unraised =
                        atTest || step == test ||
                        (entry != step && reachesWithin(entry, test, cycle, step, run));
                    const bool first = &block == test ||
                                       (!atTest && reachesWithin(entry, &block, cycle, test, run));
                    raisedFirst = raisedFirst || raised;
                    anyFirst = anyFirst || first;
                    const auto consider = [&](bool possible, unsigned raisedBefore)
                    {
                        if (!possible || !most.has_value())
                            return;
                        const std::optional<unsigned> stays = staysFrom(*counted, raisedBefore);
                        most = stays.has_value()
                                   ? std::optional(std::max(*most, *stays + (first ? 1U : 0U)))
                                   : std::nullopt;
                    };
                    consider(unraised, raisedInTest);
                    consider(raised, 1);
                }
                const bool leftAsRead = step != test && !raisedFirst;
                const std::optional<unsigned> stays =
                    leftAsRead ? staysFrom(*counted, 0) : std::optional(0U);
                if (most.has_value() && stays.has_value() &&
                    (!fewest.has_value() || *most < fewest->runs))
                    fewest = Repeat{.runs = *most,
                                    .test = test,
                                    .resets = counted->resets,
                                    .leftAsRead = leftAsRead,
                                    .stays = *stays,
                                    .first = anyFirst};
            }
            return fewest;
        }

        /// `BlockRuns` of `block` in `run`, as `blockRuns` counts them.
        std::optional<BlockRuns> runsIn(const llvm::BasicBlock& block,
                                        const llvm::CycleInfo& cycles,
                                        const llvm::DominatorTree& dominators, const RunCase& run)
        {
            // Past this many runs, only "many" matters.
            constexpr unsigned kManyRuns = 1024;
            if (!run.reached.contains(&block))
                return BlockRuns{.runs = 0, .tests = {}};
            // The innermost cycle within which a way of the run comes back to the block. Within
            // one it passes the block in once, a test whose only stay is the block stays no more
            // past the block's last run.
            const llvm::Cycle* cycle = cycles.getCycle(&block);
            std::vector<std::pair<const llvm::BasicBlock*, const llvm::Cycle*>> once;
            while (cycle != nullptr && !onCycleAvoiding(block, nullptr, *cycle, run))
            {
                for (const llvm::BasicBlock* test : cycle->blocks())
                {
                    bool stays = false;
                    bool onlyToBlock = true;
                    for (const llvm::BasicBlock* next : llvm::successors(test))
                        if (cycle->contains(next) && run.takes(test, next))
                        {
                            stays = true;
                            onlyToBlock = onlyToBlock && next == &block;
                        }
                    if (stays && onlyToBlock)
                        once.emplace_back(test, cycle);
                }
                cycle = cycle->getParentCycle();
            }
            if (cycle == nullptr)
                return BlockRuns{.runs = 1, .tests = once};
            const std::optional<Repeat> repeat = runsPerEntering(block, *cycle, dominators, run);
            if (!repeat.has_value())
                return std::nullopt;
            BlockRuns runs{.runs = repeat->runs, .tests = {{repeat->test, cycle}}};
            runs.tests.insert(runs.tests.end(), once.begin(), once.end());
            if (cycle->getParentCycle() == nullptr)
                // Nested in no other cycle, the cycle is entered once in a run of the function.
                return runs;
            // Nested in another, the runs follow those of blocks in cycles holding it. When no way
            // out of the cycle comes back in but through a block storing one of the counter's
            // constants, each entering follows such a store: the runs of an entering, times theirs.
            // When the counter rises only past a stay, an entering after none stays no more than
            // past the last: the runs of an entering, times the blocks entering it. When besides
            // no way out comes back in with none stored but through the test, which leaves on a
            // value that stays no more, a value stays once past each store: the stays past each
            // store, times the stores, and a first run per entering, times those blocks. A way out
            // elsewhere, as a `break` takes, may leave a value that stays again. The fewest is
            // kept, and the tests of the blocks it counts end too once the block made all its runs.
            const llvm::Cycle* top = cycle->getParentCycle();
            while (top->getParentCycle() != nullptr)
                top = top->getParentCycle();
            std::vector<const llvm::BasicBlock*> resetting;
            for (const llvm::StoreInst* reset : repeat->resets)
                resetting.push_back(reset->getParent());
            const auto passesReset = [&](const llvm::BasicBlock* from, const llvm::BasicBlock* to)
            {
                // Whether every way from `from` to `to` within `top` passes a resetting block.
                if (llvm::is_contained(resetting, from))
                    return true;
                std::vector<const llvm::BasicBlock*> pending{from};
                llvm::SmallPtrSet<const llvm::BasicBlock*, 16> seen{from};
                while (!pending.empty())
                {
                    const llvm::BasicBlock* at = pending.back();
                    pending.pop_back();
                    if (at == to)
                        return false;
                    for (const llvm::BasicBlock* next : llvm::successors(at))
                        if (top->contains(next) && run.takes(at, next) &&
                            !llvm::is_contained(resetting, next) && seen.insert(next).second)
                            pending.push_back(next);
                }
                return true;
            };
            bool resetEachTime = true;
            bool leftThroughTest = true;
            const llvm::SmallVector<const llvm::BasicBlock*, 4> entries = enteredBy(*cycle, run);
            std::vector<const llvm::BasicBlock*> entering;
            for (const llvm::BasicBlock* inner : cycle->blocks())
                for (const llvm::BasicBlock* next : llvm::successors(inner))
                {
                    if (cycle->contains(next) || !run.takes(inner, next))
                        continue;
                    bool reset = true;
                    for (const llvm::BasicBlock* entry : entries)
                        reset = reset && passesReset(next, entry);
                    resetEachTime = resetEachTime && reset;
                    leftThroughTest = leftThroughTest && (reset || inner == repeat->test);
                }
            for (const llvm::BasicBlock* entry : entries)
                for (const llvm::BasicBlock* from : llvm::predecessors(entry))
                    if (!cycle->contains(from) && run.takes(from, entry) &&
                        !llvm::is_contained(entering, from))
                        entering.push_back(from);
            const auto runsOf =
                [&](const std::vector<const llvm::BasicBlock*>& blocks) -> std::optional<BlockRuns>
            {
                BlockRuns total{.runs = 0, .tests = {}};
                for (const llvm::BasicBlock* each : blocks)
                {
                    if (cycles.getCycleDepth(each) >= cycle->getDepth())
                        return std::nullopt;
                    const std::optional<BlockRuns> some = runsIn(*each, cycles, dominators, run);
                    if (!some.has_value())
                        return std::nullopt;
                    total.runs = std::min(total.runs + some->runs, kManyRuns);
                    total.tests.insert(total.tests.end(), some->tests.begin(), some->tests.end());
                }
                return total;
            };
            std::optional<BlockRuns> fewest;
            const auto keep = [&](unsigned bound, const std::vector<const BlockRuns*>& ending)
            {
                if (fewest.has_value() && fewest->runs <= bound)
                    return;
                fewest = BlockRuns{.runs = std::min(bound, kManyRuns), .tests = runs.tests};
                for (const BlockRuns* each : ending)
                    fewest->tests.insert(fewest->tests.end(), each->tests.begin(),
                                         each->tests.end());
            };
            const std::optional<BlockRuns> resets = runsOf(resetting);
            if (resetEachTime && resets.has_value())
                keep(repeat->runs * resets->runs, {&*resets});
            if (const std::optional<BlockRuns> enterings = runsOf(entering);
                repeat->leftAsRead && leftThroughTest && resets.has_value() &&
                enterings.has_value())
            {
                std::vector<const BlockRuns*> ending;
                if (repeat->stays > 0)
                    ending.push_back(&*resets);
                if (repeat->first)
                    ending.push_back(&*enterings);
                keep(repeat->stays * resets->runs + (repeat->first ? enterings->runs : 0U), ending);
            }
            if (const std::optional<BlockRuns> enterings = runsOf(entering);
                repeat->leftAsRead && enterings.has_value())
                keep(repeat->runs * enterings->runs, {&*enterings});
            return fewest;
        }
    } // namespace

    std::optional<BlockRuns> blockRuns(const llvm::BasicBlock& block, const llvm::CycleInfo& cycles,
                                       const llvm::DominatorTree& dominators,
                                       llvm::ArrayRef<const llvm::CallBase*> calls)
    {
        // A run is split on no more than this many of the conditions the call leaves open, those
        // most branches repeated with the block test first: a branch on another goes either way.
        constexpr std::size_t kMostAssumed = 4;
        const llvm::Function& function = *block.getParent();
        const llvm::Cycle* around = cycles.getCycle(&block);
        if (around == nullptr)
            return BlockRuns{};
        // Coming back to a call that returns twice runs what lies past it again, on no edge: no
        // round of a cycle is counted then.
        if (function.callsFunctionThatReturnsTwice())
            return std::nullopt;
        while (around->getParentCycle() != nullptr)
            around = around->getParentCycle();
        // Each branch on an invariant condition, with the number of that condition, equal ones
        // sharing one.
        std::vector<std::pair<const llvm::BranchInst*, std::size_t>> invariant;
        std::map<InvariantCondition, std::size_t> numbers;
        for (const llvm::BasicBlock& each : function)
            if (const auto* branch = llvm::dyn_cast<llvm::BranchInst>(each.getTerminator()))
                if (const std::optional<InvariantCondition> condition =
                        invariantCondition(*branch, dominators, cycles))
                    invariant.emplace_back(
                        branch, numbers.try_emplace(*condition, numbers.size()).first->second);
        // A run takes the values one of the calls gives, and each invariant condition these leave
        // open holds throughout it or not: the most runs over every such run, and the tests each
        // run making that many ends.
        const llvm::CallBase* unknown = nullptr;
        std::optional<BlockRuns> most;
        for (const llvm::CallBase* call :
             calls.empty() ? llvm::ArrayRef<const llvm::CallBase*>(unknown) : calls)
        {
            RunCase run;
            run.call = call;
            run.dominators = &dominators;
            // The conditions left open, by number, and how many branches repeated with the block
            // test each.
            std::vector<std::size_t> open;
            std::vector<std::optional<unsigned>> repeated(numbers.size());
            for (const auto& [branch, condition] : invariant)
            {
                if (const std::optional<llvm::APInt> holds = run.valueOf(*branch->getCondition()))
                {
                    run.taken[branch->getParent()] = branch->getSuccessor(holds->isZero() ? 1 : 0);
                    continue;
                }
                if (!repeated[condition].has_value())
                    open.push_back(condition);
                repeated[condition] = repeated[condition].value_or(0U) +
                                      (around->contains(branch->getParent()) ? 1U : 0U);
            }
            llvm::stable_sort(open, [&](std::size_t first, std::size_t second)
                              { return repeated[first] > repeated[second]; });
            open.resize(std::min(open.size(), kMostAssumed));
            for (unsigned assumption = 0; assumption < (1U << open.size()); ++assumption)
            {
                RunCase assuming = run;
                for (const auto& [branch, condition] : invariant)
                {
                    const auto at =
                        static_cast<unsigned>(llvm::find(open, condition) - open.begin());
                    if (!run.taken.contains(branch->getParent()) && at < open.size())
                        assuming.taken[branch->getParent()] =
                            branch->getSuccessor(((assumption >> at) & 1U) != 0U ? 0 : 1);
                }
                std::vector<const llvm::BasicBlock*> pending{&function.getEntryBlock()};
                assuming.reached.insert(&function.getEntryBlock());
                while (!pending.empty())
                {
                    const llvm::BasicBlock* at = pending.back();
                    pending.pop_back();
                    for (const llvm::BasicBlock* next : llvm::successors(at))
                        if (assuming.takes(at, next) && assuming.reached.insert(next).second)
                            pending.push_back(next);
                }
                const std::optional<BlockRuns> runs = runsIn(block, cycles, dominators, assuming);
                if (!runs.has_value())
                    return std::nullopt;
                if (!most.has_value() || runs->runs > most->runs)
                    most = runs;
                else if (runs->runs == most->runs)
                    llvm::erase_if(
                        most->tests,
                        [&](const std::pair<const llvm::BasicBlock*, const llvm::Cycle*>& test)
                        { return !llvm::is_contained(runs->tests, test); });
            }
        }
        return most;
    }
} // namespace ctrace::concurrency::internal::analysis
