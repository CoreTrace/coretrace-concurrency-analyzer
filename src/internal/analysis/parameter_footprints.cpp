// SPDX-License-Identifier: Apache-2.0
#include "parameter_footprints.hpp"

#include "concurrency_symbol_classifier.hpp"
#include "ir_utils.hpp"
#include "synchronization_effects.hpp"
#include "thread_completion_analysis.hpp"

#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>

#include <algorithm>
#include <deque>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ctrace::concurrency::internal::analysis
{
    namespace
    {
        /// Beyond this many separate ranges a footprint keeps their span instead, which only
        /// ever widens it.
        // ponytail: one span past 16 ranges; a real interval set if wide objects need more.
        constexpr std::size_t kMaxRangesPerKind = 16;

        /// How a value relates to the parameter's object: a pointer into it, whose place the
        /// access path gives, or something reached from it — a pointer loaded out of it, or one
        /// the path cannot follow — which may point anywhere the object leads.
        enum class Reach
        {
            IntoObject,
            FromObject,
        };

        void touchWhole(ParameterFootprint::Extent& extent, AccessKind kind,
                        bool withinArray = false)
        {
            (kind == AccessKind::Write ? extent.writesWholeObject : extent.readsWholeObject) = true;
            extent.writesBeyondArray =
                extent.writesBeyondArray || (kind == AccessKind::Write && !withinArray);
        }

        void addRange(ParameterFootprint::Extent& extent, AccessKind kind,
                      ParameterFootprint::Range range)
        {
            (kind == AccessKind::Write ? extent.writes : extent.reads).push_back(range);
        }

        ParameterFootprint wholeObject()
        {
            ParameterFootprint footprint;
            for (ParameterFootprint::Extent* extent : {&footprint.all, &footprint.unshown})
            {
                touchWhole(*extent, AccessKind::Read);
                touchWhole(*extent, AccessKind::Write);
            }
            footprint.handedOn = true;
            return footprint;
        }

        void mergeRanges(std::vector<ParameterFootprint::Range>& ranges)
        {
            if (ranges.empty())
                return;

            std::sort(ranges.begin(), ranges.end(),
                      [](const ParameterFootprint::Range& lhs, const ParameterFootprint::Range& rhs)
                      { return lhs.begin < rhs.begin; });

            std::vector<ParameterFootprint::Range> merged{ranges.front()};
            for (auto it = std::next(ranges.begin()); it != ranges.end(); ++it)
            {
                ParameterFootprint::Range& last = merged.back();
                if (it->begin < last.end && it->isPicked == last.isPicked)
                {
                    last.end = std::max(last.end, it->end);
                    last.isAtomic = last.isAtomic && it->isAtomic;
                    continue;
                }
                merged.push_back(*it);
            }

            if (merged.size() > kMaxRangesPerKind)
            {
                ParameterFootprint::Range span{.begin = merged.front().begin,
                                               .end = merged.front().end,
                                               .isAtomic = true,
                                               .isPicked = true};
                for (const ParameterFootprint::Range& range : merged)
                {
                    span.end = std::max(span.end, range.end);
                    span.isAtomic = span.isAtomic && range.isAtomic;
                }
                merged = {span};
            }

            ranges = std::move(merged);
        }

        bool isIgnoredIntrinsic(const llvm::CallBase& call)
        {
            if (llvm::isa<llvm::DbgInfoIntrinsic>(call))
                return true;

            const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(&call);
            if (intrinsic == nullptr)
                return false;

            switch (intrinsic->getIntrinsicID())
            {
            case llvm::Intrinsic::lifetime_start:
            case llvm::Intrinsic::lifetime_end:
            case llvm::Intrinsic::assume:
                return true;
            default:
                return false;
            }
        }

        /// Builds one footprint by following every value derived from the parameter.
        class FootprintBuilder
        {
          public:
            FootprintBuilder(const llvm::Argument& parameter, const llvm::DataLayout& layout,
                             bool heldToTheLanguage)
                : parameter_(parameter), layout_(layout), heldToTheLanguage_(heldToTheLanguage)
            {
                note(parameter, Reach::IntoObject);
            }

            [[nodiscard]] bool nextUse(const llvm::Use*& use, Reach& reach)
            {
                while (pendingUses_.empty())
                {
                    if (pendingValues_.empty())
                        return false;

                    const llvm::Value* value = pendingValues_.front();
                    pendingValues_.pop_front();
                    for (const llvm::Use& valueUse : value->uses())
                        pendingUses_.push_back(&valueUse);
                }

                use = pendingUses_.front();
                pendingUses_.pop_front();
                reach = reach_.at(use->get());
                return true;
            }

            void note(const llvm::Value& value, Reach reach)
            {
                const auto [it, inserted] = reach_.emplace(&value, reach);
                if (inserted)
                {
                    pendingValues_.push_back(&value);
                    return;
                }

                if (reach == Reach::FromObject && it->second == Reach::IntoObject)
                {
                    it->second = Reach::FromObject;
                    pendingValues_.push_back(&value);
                }
            }

            /// Anything, anywhere in the object, and nothing the function's own accesses show.
            void escape()
            {
                for (ParameterFootprint::Extent* extent : {&footprint_.all, &footprint_.unshown})
                {
                    touchWhole(*extent, AccessKind::Read);
                    touchWhole(*extent, AccessKind::Write);
                }
                footprint_.handedOn = true;
            }

            /// The object goes to a synchronization or thread call other than as a handle it fills
            /// or passes by value, a lock it places or the attributes it starts a thread with: a
            /// thread started on it, or what the runtime does to a join's result there or to a
            /// lock whose type, place or extent is unknown, which nothing here follows.
            void handOn()
            {
                footprint_.handedOn = true;
            }

            /// Records a lock the function takes, tries or releases through `pointer`: one whose
            /// type names a primitive, at a known place, occupies the bytes that type gives; the
            /// parameter itself handed as a lock is whatever object it points to. Any other lock
            /// hands the object on, one the pointer reaches past its start among them, which may
            /// reach past its end too.
            void touchLock(const llvm::Value& pointer, Reach reach)
            {
                const std::optional<SynchronizationPlace> place = placeOfLock(pointer, reach);
                if (place.has_value() && place->designatesPrimitive &&
                    place->designated.hasKnownOffset && place->designated.byteSize != 0 &&
                    place->region.byteOffset == place->designated.byteOffset)
                    footprint_.locks.ranges.push_back(rangeOf(place->designated, false));
                else if (place.has_value() && place->isParameterItself)
                    footprint_.locks.wholeObject = true;
                else
                    handOn();
            }

            /// Records a condition or a semaphore the runtime works on through `pointer`, which no
            /// access of the function's own shows: calls on one object never conflict, but one does
            /// with whatever else writes or reads its bytes. One at an unknown place hands the
            /// object on.
            void touchWaitedOn(const llvm::Value& pointer, Reach reach)
            {
                const std::optional<ParameterFootprint::Range> bytes = waitedOnAt(pointer, reach);
                if (!bytes.has_value())
                {
                    handOn();
                    return;
                }
                addUnshown(AccessKind::Read, *bytes);
                addUnshown(AccessKind::Write, *bytes);
            }

            /// Records what the C++ library does to the part of an object it is handed at
            /// `pointer`: it reaches no further, and what it gives back or keeps leads there only.
            /// Nothing is recorded, and false returned, when the access path does not place the
            /// pointer.
            [[nodiscard]] bool touchPart(const llvm::Value& pointer, Reach reach,
                                         const DesignatedObject& part, AccessKind kind)
            {
                const std::optional<RootBinding> root =
                    reach == Reach::IntoObject ? rootInObject(pointer) : std::nullopt;
                if (!root.has_value() || !root->region.hasKnownOffset)
                    return touchElements(pointer, reach, kind, part.bytes, part.begin);
                touchReached(*root, part, kind);
                return true;
            }

            /// A function without a body, or one called through a pointer, may keep the address it
            /// is handed for anything to write through, unless the call says it does not, touches
            /// no memory and gives none back, or the function is known not to.
            void handToUnknown(const llvm::CallBase& call, unsigned argumentNumber,
                               const ConcurrencySymbolClassifier& classifier)
            {
                if (!call.doesNotCapture(argumentNumber) &&
                    (!call.doesNotAccessMemory() || call.getType()->isPointerTy()) &&
                    !classifier.keepsNoPointer(call, argumentNumber))
                    footprint_.handedOn = true;
            }

            /// Records an access the function makes itself through `pointer`, of `byteSize`
            /// bytes or, when zero, of the whole object `pointer` designates. One the access path
            /// places is an access of the function's own, shown at every call; one it cannot is
            /// not, and may be anywhere.
            void touchOwnAccess(const llvm::Value& pointer, Reach reach, AccessKind kind,
                                std::uint64_t byteSize, bool isAtomic)
            {
                const std::optional<MemoryRegion> place =
                    reach == Reach::IntoObject ? placeInObject(pointer, byteSize) : std::nullopt;
                if (!place.has_value())
                {
                    if (byteSize != 0 ? touchElements(pointer, reach, kind, byteSize)
                                      : touchObjectOfElements(pointer, reach, kind))
                        return;
                    touchWhole(footprint_.all, kind);
                    if (!placedAtCalls(pointer, reach))
                        touchWhole(footprint_.unshown, kind);
                    return;
                }

                addRange(footprint_.all, kind, rangeOf(*place, isAtomic));
            }

            /// Records `bytes` touched `past` bytes past `pointer`, at an element the language
            /// keeps in its array, whichever an index picks: an array of the object, or the one the
            /// parameter itself points into. False when nothing tells.
            [[nodiscard]] bool touchElements(const llvm::Value& pointer, Reach reach,
                                             AccessKind kind, std::uint64_t bytes,
                                             std::int64_t past = 0, bool picked = false)
            {
                if (!heldToTheLanguage_ || reach != Reach::IntoObject || past < 0)
                    return false;
                const auto places =
                    placesPointed(pointer, static_cast<std::uint64_t>(past) + bytes, layout_);
                if (!places.has_value() ||
                    llvm::any_of(*places,
                                 [this](const PointedPlace& place)
                                 {
                                     return place.base != &parameter_ ||
                                            (place.array == PointedPlace::kUnbounded &&
                                             place.offset != 0);
                                 }))
                    return false;
                for (PointedPlace place : *places)
                {
                    (place.array == 0 ? place.offset : place.within) += past;
                    const WrittenBytes touched = place.written(bytes);
                    if (!touched.bytes.has_value())
                        touchWhole(footprint_.all, kind,
                                   /*withinArray=*/place.array == PointedPlace::kUnbounded);
                    // Past so many elements, all from the first to the last.
                    const bool each = touched.times <= kMaxRangesPerKind;
                    for (std::uint64_t round = 0;
                         touched.bytes.has_value() && round < (each ? touched.times : 1); ++round)
                    {
                        const std::int64_t begin =
                            touched.offset + static_cast<std::int64_t>(round * touched.every);
                        const std::uint64_t reached =
                            *touched.bytes + (each ? 0 : (touched.times - 1) * touched.every);
                        addRange(footprint_.all, kind,
                                 {.begin = begin,
                                  .end = begin + static_cast<std::int64_t>(reached),
                                  .isAtomic = false,
                                  .isPicked = picked || place.array != 0});
                    }
                }
                return true;
            }

            /// The same of the object `pointer` designates in such an element, or of whatever the
            /// parameter itself points into.
            [[nodiscard]] bool touchObjectOfElements(const llvm::Value& pointer, Reach reach,
                                                     AccessKind kind)
            {
                if (const auto object = designatedObject(pointer, layout_))
                    return touchElements(pointer, reach, kind, object->bytes, object->begin);
                const auto exact = constantOffsetFrom(pointer, 0, layout_);
                if (!heldToTheLanguage_ || reach != Reach::IntoObject || !exact.has_value() ||
                    exact->first != &parameter_ || exact->second != 0)
                    return false;
                touchWhole(footprint_.all, kind, /*withinArray=*/true);
                return true;
            }

            /// The same of what `callee` does to the element it is handed. False when it reaches
            /// further, or hands the element on.
            [[nodiscard]] bool touchElementsThroughCallee(const llvm::Value& pointer, Reach reach,
                                                          const ParameterFootprint& callee)
            {
                if (!heldToTheLanguage_ || callee.handedOn || callee.publishes() ||
                    callee.all.writesBeyondArray ||
                    (callee.all.writesWholeObject &&
                     !touchObjectOfElements(pointer, reach, AccessKind::Write)))
                    return false;
                for (const ParameterFootprint::Range& range : callee.all.writes)
                    if (!touchElements(pointer, reach, AccessKind::Write,
                                       static_cast<std::uint64_t>(range.end - range.begin),
                                       range.begin, range.isPicked))
                        return false;
                if (callee.all.readsAnything())
                    touchWhole(footprint_.all, AccessKind::Read);
                return true;
            }

            /// Whether each side of `choice` is a place `touchElements` finds past the parameter.
            [[nodiscard]] bool choosesPlaces(const llvm::Value& choice) const
            {
                const auto places = heldToTheLanguage_ ? placesPointed(choice, /*width=*/0, layout_)
                                                       : std::optional<std::vector<PointedPlace>>{};
                return places.has_value() && llvm::all_of(*places, [this](const PointedPlace& place)
                                                          { return place.base == &parameter_; });
            }

            /// An access at the element an integer parameter picks is placed at each call, at the
            /// element the call passes or anywhere in the object when the call's is unknown.
            bool placedAtCalls(const llvm::Value& pointer, Reach reach) const
            {
                if (reach != Reach::IntoObject)
                    return false;

                const std::optional<RootBinding> root = rootInObject(pointer);
                return root.has_value() && root->index.has_value();
            }

            /// Records a thread handle the function writes through `pointer`, which no access
            /// of the function's own shows.
            void touchThreadHandle(const llvm::Value& pointer, Reach reach)
            {
                const std::optional<RootBinding> root =
                    reach == Reach::IntoObject ? rootInObject(pointer) : std::nullopt;
                if (!root.has_value() || !root->designated.hasKnownOffset ||
                    root->designated.byteSize == 0)
                {
                    touchWhole(footprint_.all, AccessKind::Write);
                    touchWhole(footprint_.unshown, AccessKind::Write);
                    return;
                }

                addUnshown(AccessKind::Write, rangeOf(root->designated, false));
            }

            /// Adds what a callee defined in the unit does through the pointer it is handed.
            /// Through a pointer the access path places, the callee's own accesses reach this
            /// function, and so does the effect inferred here for the rest: nothing of it is
            /// unshown. Through any other pointer none of it is carried, and the callee may
            /// reach anywhere the object leads. One of the C++ library reaches only the `part` of
            /// the object it is handed.
            void touchThroughCallee(const llvm::Value& pointer, Reach reach,
                                    const ParameterFootprint& callee,
                                    const std::optional<DesignatedObject>& part)
            {
                touchLocksThroughCallee(pointer, reach, callee.locks);
                const std::optional<RootBinding> root =
                    reach == Reach::IntoObject ? rootInObject(pointer) : std::nullopt;
                if (!root.has_value() || !root->region.hasKnownOffset)
                {
                    if (touchElementsThroughCallee(pointer, reach, callee))
                        return;
                    // The runtime's work on a condition the callee is handed itself stays there.
                    const std::optional<ParameterFootprint::Range> waitedOn =
                        root.has_value() ? std::nullopt : waitedOnAt(pointer, reach);
                    for (const AccessKind kind : {AccessKind::Read, AccessKind::Write})
                    {
                        const auto& [ranges, whole] =
                            kind == AccessKind::Read
                                ? std::tie(callee.all.reads, callee.all.readsWholeObject)
                                : std::tie(callee.all.writes, callee.all.writesWholeObject);
                        if (ranges.empty() && !whole)
                            continue;
                        if (waitedOn.has_value() && !whole &&
                            std::all_of(ranges.begin(), ranges.end(),
                                        [](const ParameterFootprint::Range& range)
                                        { return range.isAtomic; }))
                        {
                            addUnshown(kind, *waitedOn);
                            continue;
                        }
                        touchWhole(footprint_.all, kind);
                        if (!root.has_value())
                            touchWhole(footprint_.unshown, kind);
                    }
                    footprint_.handedOn = footprint_.handedOn || callee.handedOn;
                    footprint_.publishedAnywhere =
                        footprint_.publishedAnywhere || callee.publishes();
                    return;
                }

                const std::int64_t shift = root->region.byteOffset;
                footprint_.handedOn = footprint_.handedOn || callee.handedOn;
                footprint_.publishedAnywhere =
                    footprint_.publishedAnywhere || callee.publishedAnywhere;
                for (const ParameterFootprint::Range& range : callee.publishedAt)
                {
                    footprint_.publishedAt.push_back(
                        {range.begin + shift, range.end + shift, range.isAtomic});
                }
                for (const ParameterFootprint::Range& range : callee.all.reads)
                {
                    addRange(footprint_.all, AccessKind::Read,
                             {range.begin + shift, range.end + shift, range.isAtomic});
                }
                for (const ParameterFootprint::Range& range : callee.all.writes)
                {
                    addRange(
                        footprint_.all, AccessKind::Write,
                        {range.begin + shift, range.end + shift, range.isAtomic, range.isPicked});
                }
                if (callee.all.readsWholeObject)
                    touchReached(*root, part, AccessKind::Read);
                if (callee.all.writesWholeObject)
                    touchReached(*root, part, AccessKind::Write,
                                 /*withinArray=*/!callee.all.writesBeyondArray);
            }

            /// Adds a call to a function without a body: what its declaration allows, over the
            /// whole object the pointer designates, or over the `part` the C++ library is handed.
            /// The effect inferred at that call is an access of the function's own when the pointer
            /// is placed.
            void touchThroughDeclaration(const llvm::Value& pointer, Reach reach, AccessKind kind,
                                         const std::optional<DesignatedObject>& part)
            {
                const std::optional<RootBinding> root =
                    reach == Reach::IntoObject ? rootInObject(pointer) : std::nullopt;
                if (!root.has_value())
                {
                    touchWhole(footprint_.all, kind);
                    touchWhole(footprint_.unshown, kind);
                    return;
                }
                // A function that may reach further is handed the object on.
                if ((!root->region.hasKnownOffset || root->designated.byteSize == 0) &&
                    touchObjectOfElements(pointer, reach, kind))
                    return;
                touchReached(*root, part, kind);
            }

            /// Records `load`, a read through a pointer into the object or into what it leads to,
            /// whose value may be an address.
            void noteReadOut(const llvm::LoadInst& load)
            {
                readOut_.insert(&load);
                note(load, Reach::FromObject);
            }

            /// Whether `value` is a pointer read through such a pointer, not one formed from the
            /// object's own address.
            [[nodiscard]] bool isReadOut(const llvm::Value& value) const
            {
                return readOut_.contains(value.stripPointerCasts());
            }

            /// Whether `pointer`, reached `reach`, is the parameter itself, through the copies
            /// made of it, as the access path and the lock place both see it: whatever a callee
            /// does through it, accesses and locks, lands where the function's own do.
            [[nodiscard]] bool isParameterItself(const llvm::Value& pointer, Reach reach) const
            {
                const std::optional<RootBinding> root =
                    reach == Reach::IntoObject ? rootInObject(pointer) : std::nullopt;
                const std::optional<SynchronizationPlace> lock = placeOfLock(pointer, reach);
                return root.has_value() && root->region.hasKnownOffset &&
                       root->region.byteOffset == 0 && lock.has_value() && lock->isParameterItself;
            }

            /// Records a store of a pointer read out of memory the object leads to, into what may be
            /// a place in the object. `finish` tells whether it is.
            void moveWithin(const llvm::StoreInst& store)
            {
                movedWithin_.push_back(&store);
            }

            [[nodiscard]] ParameterFootprint finish()
            {
                // A pointer read out of what the object leads to and put back in the object hands
                // on nothing a reader of the object could not reach already; put anywhere else, it
                // may hand on what it designates, the object itself included.
                for (const llvm::StoreInst* store : movedWithin_)
                {
                    const auto it = reach_.find(store->getPointerOperand());
                    if (it == reach_.end() || it->second != Reach::IntoObject)
                    {
                        escape();
                        break;
                    }
                    const std::optional<MemoryRegion> place =
                        placeInObject(*store->getPointerOperand(),
                                      layout_.getTypeStoreSize(store->getValueOperand()->getType())
                                          .getFixedValue());
                    if (place.has_value())
                        footprint_.publishedAt.push_back(rangeOf(*place, false));
                    else
                        footprint_.publishedAnywhere = true;
                }
                for (ParameterFootprint::Extent* extent : {&footprint_.all, &footprint_.unshown})
                {
                    mergeRanges(extent->reads);
                    mergeRanges(extent->writes);
                }
                mergeRanges(footprint_.locks.ranges);
                mergeRanges(footprint_.publishedAt);
                return std::move(footprint_);
            }

          private:
            /// Records bytes the function touches without an access of its own showing it.
            void addUnshown(AccessKind kind, const ParameterFootprint::Range& bytes)
            {
                addRange(footprint_.all, kind, bytes);
                addRange(footprint_.unshown, kind, bytes);
            }

            /// The bytes the runtime works on through `pointer`, a condition or a semaphore at a
            /// known place. The parameter handed as such an object starts with it.
            [[nodiscard]] std::optional<ParameterFootprint::Range>
            waitedOnAt(const llvm::Value& pointer, Reach reach) const
            {
                const std::optional<SynchronizationPlace> place = placeOfLock(pointer, reach);
                if (place.has_value() && place->isParameterItself)
                    return ParameterFootprint::Range{.begin = 0, .end = 1, .isAtomic = true};
                if (!place.has_value() || !place->designated.hasKnownOffset ||
                    place->designated.byteSize == 0)
                    return std::nullopt;
                return rangeOf(place->designated, /*isAtomic=*/true);
            }

            /// Carries the locks a callee takes through the pointer it is handed: its ranges move
            /// to where the pointer points, and the parameter it takes as a lock is whatever lock
            /// the pointer designates. A pointer the access path does not place hands the object
            /// on.
            void touchLocksThroughCallee(const llvm::Value& pointer, Reach reach,
                                         const ParameterFootprint::Locks& callee)
            {
                if (callee.ranges.empty() && !callee.wholeObject)
                    return;

                const std::optional<SynchronizationPlace> place = placeOfLock(pointer, reach);
                if (!place.has_value() || !place->region.hasKnownOffset)
                {
                    handOn();
                    return;
                }
                const std::int64_t shift = place->region.byteOffset;
                for (const ParameterFootprint::Range& range : callee.ranges)
                    footprint_.locks.ranges.push_back(
                        {range.begin + shift, range.end + shift, false});
                if (callee.wholeObject)
                    touchLock(pointer, reach);
            }

            /// Where `pointer`, handed to a lock, points into the parameter's object, when the
            /// access path places it there.
            std::optional<SynchronizationPlace> placeOfLock(const llvm::Value& pointer,
                                                            Reach reach) const
            {
                if (reach != Reach::IntoObject)
                    return std::nullopt;

                std::optional<SynchronizationPlace> place =
                    resolveSynchronizationPlace(pointer, layout_);
                if (!place.has_value() || place->argumentIndex != parameter_.getArgNo())
                    return std::nullopt;
                return place;
            }

            static ParameterFootprint::Range rangeOf(const MemoryRegion& region, bool isAtomic)
            {
                return {region.byteOffset,
                        region.byteOffset + static_cast<std::int64_t>(region.byteSize), isAtomic};
            }

            std::optional<RootBinding> rootInObject(const llvm::Value& pointer) const
            {
                std::optional<RootBinding> root = resolveTrackedRoot(pointer, &layout_, 0);
                if (!root.has_value() || root->kind != RootBindingKind::Argument ||
                    root->argumentIndex != parameter_.getArgNo())
                {
                    return std::nullopt;
                }
                return root;
            }

            std::optional<MemoryRegion> placeInObject(const llvm::Value& pointer,
                                                      std::uint64_t byteSize) const
            {
                const std::optional<RootBinding> root =
                    resolveTrackedRoot(pointer, &layout_, byteSize);
                if (!root.has_value() || root->kind != RootBindingKind::Argument ||
                    root->argumentIndex != parameter_.getArgNo())
                {
                    return std::nullopt;
                }

                const MemoryRegion region = byteSize != 0 ? root->region : root->designated;
                if (!region.hasKnownOffset || region.byteSize == 0)
                    return std::nullopt;
                return region;
            }

            /// The object `root` designates, in `all`; its own access, so not in `unshown`.
            void touchReached(const RootBinding& root, const std::optional<DesignatedObject>& part,
                              AccessKind kind, bool withinArray = false)
            {
                if (part.has_value() && root.region.hasKnownOffset)
                {
                    const std::int64_t begin = root.region.byteOffset + part->begin;
                    addRange(footprint_.all, kind,
                             {.begin = begin,
                              .end = begin + static_cast<std::int64_t>(part->bytes),
                              .isAtomic = false});
                    return;
                }
                const MemoryRegion& designated = root.designated;
                if (!designated.hasKnownOffset || designated.byteSize == 0)
                {
                    touchWhole(footprint_.all, kind, withinArray);
                    return;
                }
                addRange(footprint_.all, kind, rangeOf(designated, false));
            }

            const llvm::Argument& parameter_;
            const llvm::DataLayout& layout_;
            const bool heldToTheLanguage_;
            ParameterFootprint footprint_;
            std::unordered_map<const llvm::Value*, Reach> reach_;
            std::unordered_set<const llvm::Value*> readOut_;
            std::vector<const llvm::StoreInst*> movedWithin_;
            std::deque<const llvm::Value*> pendingValues_;
            std::deque<const llvm::Use*> pendingUses_;
        };

        /// Lifecycle calls whose first argument is the thread handle they write.
        bool writesThreadHandle(CallKind kind)
        {
            switch (kind)
            {
            case CallKind::PThreadCreate:
            case CallKind::StdThreadCtor:
            case CallKind::StdJThreadCtor:
            case CallKind::StdThreadMove:
            case CallKind::StdThreadJoin:
            case CallKind::StdThreadDetach:
            case CallKind::StdThreadDtor:
                return true;
            default:
                return false;
            }
        }

        /// Whether a value of this type may hold an address. Plain numbers do not lead anywhere,
        /// and following them would take every copy of a field for an escape.
        bool mayCarryAddress(const llvm::Type* type)
        {
            return !type->isVoidTy() && !type->isIntegerTy() && !type->isFloatingPointTy();
        }

        std::uint64_t storeSizeOf(const llvm::DataLayout& layout, llvm::Type* type)
        {
            if (type == nullptr || !type->isSized())
                return 0;

            return layout.getTypeStoreSize(type).getFixedValue();
        }

        std::uint64_t constantLength(const llvm::MemIntrinsic& intrinsic)
        {
            const auto* length = llvm::dyn_cast<llvm::ConstantInt>(intrinsic.getLength());
            return length == nullptr ? 0 : length->getZExtValue();
        }

        /// The value read back from a local variable the pointer was stored in carries the
        /// pointer on; a search of the C++ library for it keeps nothing. A variable used any other
        /// way lets the pointer escape.
        bool forwardThroughLocalVariable(const llvm::AllocaInst& variable, Reach reach,
                                         FootprintBuilder& builder)
        {
            for (const llvm::Use& use : variable.uses())
            {
                const llvm::User* user = use.getUser();
                if (llvm::isa<llvm::StoreInst>(user))
                    continue;

                if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(user))
                {
                    builder.note(*load, reach);
                    continue;
                }

                if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user);
                    call != nullptr &&
                    (isIgnoredIntrinsic(*call) ||
                     (call->isArgOperand(&use) && ConcurrencySymbolClassifier::comparesWith(
                                                      *call, call->getArgOperandNo(&use)))))
                {
                    continue;
                }

                return false;
            }

            return true;
        }
    } // namespace

    bool ParameterFootprint::Extent::readsAnything() const noexcept
    {
        return readsWholeObject || !reads.empty();
    }

    bool ParameterFootprint::Extent::writesAnything() const noexcept
    {
        return writesWholeObject || !writes.empty();
    }

    ParameterFootprints::ParameterFootprints(const ConcurrencySymbolClassifier& classifier,
                                             const llvm::DataLayout& layout,
                                             std::function<bool(const llvm::StoreInst&)> leftOut,
                                             bool heldToTheLanguage)
        : classifier_(classifier), layout_(layout), leftOut_(std::move(leftOut)),
          heldToTheLanguage_(heldToTheLanguage)
    {
    }

    ParameterFootprint ParameterFootprints::of(const llvm::Function& function,
                                               unsigned argumentIndex)
    {
        const auto key = std::make_pair(&function, argumentIndex);
        if (const auto cached = cache_.find(key); cached != cache_.end())
            return cached->second;

        if (function.isDeclaration() || argumentIndex >= function.arg_size() ||
            !inProgress_.insert(key).second)
        {
            return wholeObject();
        }

        ParameterFootprint footprint = compute(function, argumentIndex);
        inProgress_.erase(key);
        cache_.emplace(key, footprint);
        return footprint;
    }

    ParameterFootprint ParameterFootprints::compute(const llvm::Function& function,
                                                    unsigned argumentIndex)
    {
        const llvm::Argument& parameter = *function.getArg(argumentIndex);
        if (!parameter.getType()->isPointerTy())
            return {};

        FootprintBuilder builder(parameter, layout_, heldToTheLanguage_);
        const llvm::Use* use = nullptr;
        Reach reach = Reach::IntoObject;
        while (builder.nextUse(use, reach))
        {
            const llvm::Value& value = *use->get();
            const llvm::User* user = use->getUser();

            if (const auto* gep = llvm::dyn_cast<llvm::GEPOperator>(user))
            {
                if (gep->getPointerOperand() == &value)
                    builder.note(*gep, reach);
                else
                    builder.escape();
                continue;
            }

            if (llvm::isa<llvm::BitCastInst>(user) || llvm::isa<llvm::AddrSpaceCastInst>(user))
            {
                builder.note(*user, reach);
                continue;
            }

            if (llvm::isa<llvm::PHINode>(user) || llvm::isa<llvm::SelectInst>(user))
            {
                builder.note(*user, builder.choosesPlaces(*user) ? reach : Reach::FromObject);
                continue;
            }

            if (llvm::isa<llvm::ICmpInst>(user) || llvm::isa<llvm::ReturnInst>(user))
                continue;

            if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(user))
            {
                builder.touchOwnAccess(value, reach, AccessKind::Read,
                                       storeSizeOf(layout_, load->getType()), load->isAtomic());
                // What is read out of the object may lead further into memory the object owns.
                if (mayCarryAddress(load->getType()))
                    builder.noteReadOut(*load);
                continue;
            }

            if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(user))
            {
                if (store->getPointerOperand() == &value)
                {
                    if (leftOut_ && leftOut_(*store))
                        continue;
                    builder.touchOwnAccess(
                        value, reach, AccessKind::Write,
                        storeSizeOf(layout_, store->getValueOperand()->getType()),
                        store->isAtomic());
                    continue;
                }

                const auto* variable = llvm::dyn_cast<llvm::AllocaInst>(
                    store->getPointerOperand()->stripPointerCasts());
                if (variable != nullptr)
                {
                    if (!forwardThroughLocalVariable(*variable, reach, builder))
                        builder.escape();
                }
                else if (builder.isReadOut(value))
                    builder.moveWithin(*store);
                else
                    builder.escape();
                continue;
            }

            if (const auto* atomicRmw = llvm::dyn_cast<llvm::AtomicRMWInst>(user))
            {
                if (atomicRmw->getPointerOperand() != &value)
                {
                    builder.escape();
                    continue;
                }
                builder.touchOwnAccess(value, reach, AccessKind::Write,
                                       storeSizeOf(layout_, atomicRmw->getType()), true);
                continue;
            }

            if (const auto* exchange = llvm::dyn_cast<llvm::AtomicCmpXchgInst>(user))
            {
                if (exchange->getPointerOperand() != &value)
                {
                    builder.escape();
                    continue;
                }
                builder.touchOwnAccess(
                    value, reach, AccessKind::Write,
                    storeSizeOf(layout_, exchange->getCompareOperand()->getType()), true);
                continue;
            }

            if (const auto* call = llvm::dyn_cast<llvm::CallBase>(user))
            {
                if (isIgnoredIntrinsic(*call))
                    continue;

                if (!call->isArgOperand(use))
                {
                    // Called through, or bundled: nothing says what happens to it.
                    builder.escape();
                    continue;
                }

                const unsigned argumentNumber = call->getArgOperandNo(use);
                if (const auto* intrinsic = llvm::dyn_cast<llvm::MemIntrinsic>(call))
                {
                    const bool isDestination = argumentNumber == 0;
                    builder.touchOwnAccess(value, reach,
                                           isDestination ? AccessKind::Write : AccessKind::Read,
                                           constantLength(*intrinsic), false);
                    continue;
                }

                // Synchronization is understood where it happens, not as data. Starting, joining
                // or detaching a thread still writes the handle it is given, which is part of the
                // object when the object holds its thread, and taking, trying or releasing a lock
                // writes the lock's bytes; no access of the function's own shows either write. The
                // attributes a thread is started with are only read, and reach no thread; a handle
                // joined or detached by value names a thread, and nothing of the object. A guard
                // takes the locks it is handed after itself, and gives their address to no one.
                if (const CallKind kind = classifier_.classify(*call); kind != CallKind::Unknown)
                {
                    const bool guards = kind == CallKind::StdLockGuardCtor ||
                                        kind == CallKind::StdLockGuardDeferredCtor;
                    if (writesThreadHandle(kind) && argumentNumber == 0)
                        builder.touchThreadHandle(value, reach);
                    else if ((plainLockEffect(kind).has_value() &&
                              argumentNumber == kLockOperandIndex) ||
                             (guards && argumentNumber > 0))
                        builder.touchLock(value, reach);
                    else if (!isThreadAttributes(kind, argumentNumber) &&
                             !isThreadHandleValue(kind, argumentNumber))
                        builder.handOn();
                    continue;
                }
                // Thread identifiers compared name threads, as a handle joined by value does, and
                // nothing of the object.
                if (classifier_.comparesThreadIdentifiers(*call))
                    continue;
                // The runtime alone changes a condition or a semaphore in use, as it does a lock.
                if (classifier_.waitsOnOrWakes(*call, argumentNumber))
                {
                    builder.touchWaitedOn(value, reach);
                    continue;
                }

                const llvm::Function* callee = classifier_.directCallee(*call);
                if (heldToTheLanguage_ && callee != nullptr && callee->isDeclaration() &&
                    fillsBytesOnly(*callee) && call->use_empty())
                {
                    const auto* length = llvm::dyn_cast<llvm::ConstantInt>(
                        call->getArgOperand(kFilledLengthOperand));
                    builder.touchOwnAccess(
                        value, reach, argumentNumber == 0 ? AccessKind::Write : AccessKind::Read,
                        length != nullptr ? length->getZExtValue() : 0, false);
                    continue;
                }
                const std::optional<DesignatedObject> part =
                    callee != nullptr && ConcurrencySymbolClassifier::isStandardLibrary(*callee)
                        ? partHanded(*call, argumentNumber, layout_)
                        : std::nullopt;
                if (heldToTheLanguage_ && part.has_value() &&
                    builder.touchPart(value, reach, *part,
                                      classifier_.onlyReads(*call, argumentNumber)
                                          ? AccessKind::Read
                                          : AccessKind::Write))
                    continue;
                if (callee != nullptr && !callee->isDeclaration() &&
                    argumentNumber < callee->arg_size())
                {
                    // The function calling itself on the parameter itself does to the object what
                    // the footprint being worked out holds already.
                    if (callee != &function || argumentNumber != argumentIndex ||
                        !builder.isParameterItself(value, reach))
                        builder.touchThroughCallee(value, reach, of(*callee, argumentNumber), part);
                }
                else
                {
                    if (!call->doesNotAccessMemory(argumentNumber))
                    {
                        builder.touchThroughDeclaration(value, reach,
                                                        classifier_.onlyReads(*call, argumentNumber)
                                                            ? AccessKind::Read
                                                            : AccessKind::Write,
                                                        part);
                    }
                    builder.handToUnknown(*call, argumentNumber, classifier_);
                }

                // A pointer returned by a call handed the object may lead anywhere it does.
                if (mayCarryAddress(call->getType()) && !call->use_empty() &&
                    !classifier_.returnsApart(*call, argumentNumber))
                    builder.note(*call, Reach::FromObject);
                continue;
            }

            builder.escape();
        }

        return builder.finish();
    }
} // namespace ctrace::concurrency::internal::analysis
