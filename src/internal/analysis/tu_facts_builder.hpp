// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "facts.hpp"

namespace llvm
{
    class Module;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    class ProgramSymbolIndex;
    struct FactSelection;

    class TUFactsBuilder
    {
      public:
        /// `selection` says which facts the caller's rules read; whatever they do not read is
        /// left empty and never computed.
        /// `program` carries what the whole project knows and this module cannot see on its own:
        /// a thread entry spawned from another unit, a global declared here and defined there.
        /// Null for a single-unit run, where those questions have no answer.
        /// `unit` is the module's place in `program`, whose facts about the module itself it
        /// leaves out; it is meaningless without a program.
        [[nodiscard]] TUFacts build(const llvm::Module& module, const FactSelection& selection,
                                    const ProgramSymbolIndex* program = nullptr,
                                    std::size_t unit = 0) const;
    };
} // namespace ctrace::concurrency::internal::analysis
