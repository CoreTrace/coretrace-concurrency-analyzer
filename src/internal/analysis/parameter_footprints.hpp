// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace llvm
{
    class DataLayout;
    class Function;
    class StoreInst;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    class ConcurrencySymbolClassifier;

    /// What a function may do to the object one of its pointer parameters designates, following
    /// the calls it makes. Offsets are relative to where the parameter points.
    struct ParameterFootprint
    {
        struct Range
        {
            std::int64_t begin = 0;
            std::int64_t end = 0;
            bool isAtomic = false;
            /// The bytes may be left alone: an index picks among the elements they are part of.
            bool isPicked = false;
        };

        /// Bytes read and written, apart. A flag is set when that may be anywhere in the
        /// object: through a pointer loaded from it, through an access the access path cannot
        /// place, or once the parameter has escaped. `writesBeyondArray` tells of the writes that
        /// these are more than elements, picked by an index or a walk, of the array the parameter
        /// points into.
        struct Extent
        {
            std::vector<Range> reads;
            std::vector<Range> writes;
            bool readsWholeObject = false;
            bool writesWholeObject = false;
            bool writesBeyondArray = false;

            [[nodiscard]] bool readsAnything() const noexcept;
            [[nodiscard]] bool writesAnything() const noexcept;
        };

        /// The locks the function takes, tries or releases through the parameter, which `all`
        /// leaves out: the runtime changes them under its own synchronization, so no data access
        /// shows them, but their bytes change. Each range is a lock whose type names a primitive,
        /// placed and sized by that type; `wholeObject` is the parameter itself handed as a lock,
        /// whatever object it points to.
        struct Locks
        {
            std::vector<Range> ranges;
            bool wholeObject = false;
        };

        /// Everything the function does through the parameter.
        Extent all;
        /// The part of `all` none of the function's own accesses shows at a call: what it reaches
        /// without the access path placing it, the thread handles it starts, joins or detaches and,
        /// atomic as the runtime orders those calls, the conditions and semaphores it waits on or
        /// wakes. Its own accesses reach every call, with the locks held around them.
        Extent unshown;
        Locks locks;
        /// Whether the function hands the object on to something that may write it beyond its own
        /// accesses, which `all` leaves out since synchronization is understood where it happens:
        /// a thread it starts on it, a synchronization or thread call other than as a thread handle
        /// it fills or passes by value, a lock `locks` places or the attributes it starts a thread
        /// with, a function that may keep its address, or an escape.
        bool handedOn = false;
        /// Where the function puts back in the object a pointer it read out of what the object
        /// leads to, anywhere in it with `publishedAnywhere`. That hands the object on to no one
        /// who could not read it already, but leaves one more copy where whoever reaches the
        /// object may read it: one who follows it there may write anything it leads to, the
        /// object included.
        std::vector<Range> publishedAt;
        bool publishedAnywhere = false;

        /// Whether the function puts such a pointer back in the object anywhere.
        [[nodiscard]] bool publishes() const noexcept
        {
            return publishedAnywhere || !publishedAt.empty();
        }
    };

    /// Footprints of the functions a module defines, computed on demand and kept for the module.
    class ParameterFootprints
    {
      public:
        /// The footprints leave out the stores `leftOut` holds of. With `heldToTheLanguage`, a
        /// variable index keeps to its array, and the C++ library to the part of an object it is
        /// handed; without it, the code of the library is read as any other, which shows how two
        /// threads meet in what the part owns.
        ParameterFootprints(const ConcurrencySymbolClassifier& classifier,
                            const llvm::DataLayout& layout,
                            std::function<bool(const llvm::StoreInst&)> leftOut = {},
                            bool heldToTheLanguage = false);

        /// Footprint of the definition `function` on its parameter `argumentIndex`. A parameter
        /// reached again while its own footprint is being computed may do anything.
        [[nodiscard]] ParameterFootprint of(const llvm::Function& function, unsigned argumentIndex);

        /// The classifier the footprints read calls with.
        [[nodiscard]] const ConcurrencySymbolClassifier& classifier() const noexcept
        {
            return classifier_;
        }

      private:
        [[nodiscard]] ParameterFootprint compute(const llvm::Function& function,
                                                 unsigned argumentIndex);

        const ConcurrencySymbolClassifier& classifier_;
        const llvm::DataLayout& layout_;
        std::function<bool(const llvm::StoreInst&)> leftOut_;
        bool heldToTheLanguage_;
        std::map<std::pair<const llvm::Function*, unsigned>, ParameterFootprint> cache_;
        std::set<std::pair<const llvm::Function*, unsigned>> inProgress_;
    };
} // namespace ctrace::concurrency::internal::analysis
