// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace llvm
{
    class DataLayout;
    class Function;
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
        };

        /// Bytes read and written, apart. A flag is set when that may be anywhere in the
        /// object: through a pointer loaded from it, through an access the access path cannot
        /// place, or once the parameter has escaped.
        struct Extent
        {
            std::vector<Range> reads;
            std::vector<Range> writes;
            bool readsWholeObject = false;
            bool writesWholeObject = false;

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
        /// The part of `all` none of the function's own accesses shows at a call: what it
        /// reaches without the access path placing it, and the thread handles it starts, joins
        /// or detaches. Its own accesses reach every call, with the locks held around them.
        Extent unshown;
        Locks locks;
        /// Whether the function hands the object on to something that may write it beyond its own
        /// accesses, which `all` leaves out since synchronization is understood where it happens:
        /// a thread it starts on it, a synchronization or thread call other than as a thread handle
        /// it fills or passes by value, a lock `locks` places or the attributes it starts a thread
        /// with, a function that may keep its address, or an escape.
        bool handedOn = false;
        /// Where the function may leave the address of the object in the object itself, anywhere
        /// with `ownAddressAnywhere`, in the footprint `ifOwnAddressStaysPrivate` gives: there such
        /// a store hands the object to no one, as long as the function reads none of those bytes
        /// without following them as an address. `of` counts the store as an escape and leaves
        /// both empty.
        std::vector<Range> ownAddressAt;
        bool ownAddressAnywhere = false;
        /// The bytes the function may read without following them as an address, anywhere with
        /// `unfollowedReadAnywhere`: as a number, as the source of a copy or of an atomic
        /// exchange, through a function without a body, or through a callee, any of whose reads
        /// may be one. An address read there goes where nothing follows it.
        std::vector<Range> unfollowedReads;
        bool unfollowedReadAnywhere = false;
    };

    /// Footprints of the functions a module defines, computed on demand and kept for the module.
    class ParameterFootprints
    {
      public:
        ParameterFootprints(const ConcurrencySymbolClassifier& classifier,
                            const llvm::DataLayout& layout);

        /// Footprint of the definition `function` on its parameter `argumentIndex`. A parameter
        /// reached again while its own footprint is being computed may do anything. A store of
        /// the object's address into the object itself is an escape: whoever reaches the object
        /// may read that copy.
        [[nodiscard]] ParameterFootprint of(const llvm::Function& function, unsigned argumentIndex);

        /// The same footprint, for an object nothing but the function and its caller reaches: a
        /// copy of the object's address the function leaves in the object then hands the object
        /// on only once the function reads it without following it as an address. The caller
        /// proves that no other thread reaches the object and that it reads no such copy itself.
        [[nodiscard]] ParameterFootprint ifOwnAddressStaysPrivate(const llvm::Function& function,
                                                                  unsigned argumentIndex);

      private:
        /// What a store of the object's address into the object itself counts as.
        enum class OwnAddress
        {
            Escapes,
            StaysPrivate,
        };
        using Key = std::tuple<const llvm::Function*, unsigned, OwnAddress>;

        [[nodiscard]] ParameterFootprint cached(const llvm::Function& function,
                                                unsigned argumentIndex, OwnAddress ownAddress);
        [[nodiscard]] ParameterFootprint compute(const llvm::Function& function,
                                                 unsigned argumentIndex, OwnAddress ownAddress);

        const ConcurrencySymbolClassifier& classifier_;
        const llvm::DataLayout& layout_;
        std::map<Key, ParameterFootprint> cache_;
        std::set<Key> inProgress_;
    };
} // namespace ctrace::concurrency::internal::analysis
