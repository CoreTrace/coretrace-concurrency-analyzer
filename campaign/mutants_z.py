# The mutants of round 19's last review: the code of any unit the C++ library, a handler or a wait runs, and what an
# object gives of its own address. Each: (name, source, old text, new text).
A = 'src/internal/analysis/'
CLA, THC = A + 'concurrency_symbol_classifier.cpp', A + 'thread_completion_analysis.cpp'
LIB = [
 ('z01_no_function_handed', CLA, 'return type.contains("(*");', 'return false;'),
 ('z02_every_operand_a_function', CLA, 'return type.contains("(*");', 'return true;'),
 ('z03_place_not_told_no_function', CLA, 'return !types.has_value() || llvm::any_of(*types, leadsToOne);', 'return false;'),
 ('z04_no_class_of_the_program', CLA, '                !kKnown.contains(std::string_view(name).substr(first, at - first)))\n                return false;', '                !kKnown.contains(std::string_view(name).substr(first, at - first)))\n                return true;'),
 ('z05_always_a_class_of_the_program', CLA, '                return false;\n        }\n        return true;\n    }\n\n    bool ConcurrencySymbolClassifier::keepsNoPointer', '                return false;\n        }\n        return false;\n    }\n\n    bool ConcurrencySymbolClassifier::keepsNoPointer'),
 ('z06_only_const_members', CLA, 'return llvm::StringRef("rVKRO").contains(letter);', 'return letter == \'K\';'),
 ('z07_any_folder_named_as_the_library_s', CLA, 'definition->getFilename().split("include/").second.contains("c++/")', 'definition->getFilename().contains("c++/")'),
 ('z08_no_count_stored', CLA, "                if (text[at] == 'n')\n                    return true;\n", ''),
 ('z09_terminate_takes_a_function', CLA, ' || !callee->getName().contains("_Z")', ''),
]
RUN = [
 ('z10_pointers_caught_as_exceptions', THC, 'return !type.starts_with("_ZTIP");', 'return true;'),
 ('z11_exceptions_of_the_program_as_the_library_s', THC, '                                              return !type.consume_front("_ZTI") ||', '                                              return true || !type.consume_front("_ZTI") ||'),
 ('z12_calls_on_an_exception_unknown', THC, 'direct.runs.push_back(runs != nullptr ? runs : catcherOf(*call));', 'direct.runs.push_back(runs);'),
 ('z13_exceptions_any_object', THC, '            if (isException(value))\n                return true;\n', ''),
 ('z14_functions_always_named', THC, '                    !namesFunctions(*argument, callee->getParent()->getDataLayout()))', '                    false)'),
 ('z15_functions_never_named', THC, '                    !namesFunctions(*argument, callee->getParent()->getDataLayout()))', '                    true)'),
 ('z16_functions_by_reference_unnamed', THC, '            if (local == nullptr)\n                return named(handed);', '            if (true)\n                return named(handed);'),
 ('z17_functions_handed_to_the_library_forgotten', THC, '            return runs == nullptr || runs->isDeclaration() || runs->isInterposable() ||\n                   ConcurrencySymbolClassifier::isStandardLibrary(*runs);', '            return runs == nullptr || runs->isDeclaration() || runs->isInterposable();'),
 ('z18_sides_of_a_choice_lost', THC, '                const auto pointed = placesPointed(pointer, /*width=*/0, layout);\n                if (!pointed.has_value() && elsewhere(pointer))\n                    places.push_back({.place = &pointer});', '                const std::optional<std::vector<PointedPlace>> pointed;\n                if (!pointed.has_value() && elsewhere(pointer))\n                    places.push_back({.place = &pointer});'),
 ('z19_virtual_functions_called_by_pointer', THC, ' ||\n                                                  table->getName().starts_with("_ZTV")', ''),
 ('z20_no_table_calls_back', THC, 'table->hasAppendingLinkage() ||\n                                                  table->getName().starts_with("_ZTV")', 'true'),
 ('z21_unknown_code_calls_no_virtual_function', THC, '                addRunBack();\n                addVirtual(/*ofTheLibrary=*/false);\n            }', '                addRunBack();\n            }'),
 ('z22_functions_of_other_units_never_run_back', THC, '                    if (!back.isIntrinsic() && !callsHere(back, classifier_).has_value() &&', '                    if (!back.isDeclaration() && !callsHere(back, classifier_).has_value() &&'),
 ('z23_functions_the_library_names_forgotten', THC, '                            addCalledUnseen(*handed);\n', '                            ;\n'),
 ('z24_runtime_runs_nothing_back', THC, '                            if (handed->isDeclaration())\n                                addRunBack();\n', ''),
 ('z25_callables_hold_functions_seen', THC, '                    else if (callsAny)\n                        add(nullptr);\n', ''),
 ('z26_functions_handed_run_all_back', THC, 'called == nullptr || !llvm::isa<llvm::Argument>(called))', 'true)'),
 ('z27_library_calls_on_its_own_classes_only', THC, 'addVirtual(ConcurrencySymbolClassifier::namesOnlyTheLibrary(function));', 'addVirtual(true);'),
 ('z28_library_calls_on_every_class', THC, 'addVirtual(ConcurrencySymbolClassifier::namesOnlyTheLibrary(function));', 'addVirtual(false);'),
 ('z29_pointers_to_members_never_virtual', THC, '                        if (called == nullptr || llvm::isa<llvm::PHINode, llvm::SelectInst>(called))\n                            addVirtual(/*ofTheLibrary=*/false);\n', ''),
 ('z30_waits_run_nothing', THC, 'return callsStandardLibrary(call, classifier) && !callee->isDeclaration() ? callee\n', 'return false && callsStandardLibrary(call, classifier) && !callee->isDeclaration() ? callee\n'),
 ('z31_object_gives_its_own_address', THC, '                       (place.object != &object_ &&\n                        ((global', '                       (\n                        ((global'),
 ('z32_visible_holders_read_here_only', THC, '((global != nullptr && !global->hasLocalLinkage()) ||\n                         KeptAddresses(classifier_).keeps(*place.object))', '(KeptAddresses(classifier_).keeps(*place.object))'),
 ('z33_table_of_a_class_as_its_base', THC, 'constexpr unsigned kFirstBase = 2;', 'constexpr unsigned kFirstBase = 0;'),
 ('z34_bases_forgotten', THC, '                    return part->getType()->isPointerTy() &&\n                           derivesFromStandardLibrary', '                    return false && part->getType()->isPointerTy() &&\n                           derivesFromStandardLibrary'),
 ('z35_exceptions_of_other_units_untold', THC, ' ||\n                     catchesException(*runs))\n                library.add(runs);', ')\n                library.add(runs);'),
]
# Those of the earlier checks whose text has moved since.
AGAIN = [
 ('z40_unknown_code_runs_nothing_back', THC, '                if (std::exchange(runBack_, true))\n                    return;\n', '                return;\n'),
 ('z41_unknown_code_runs_entries_too', THC, '                    if (!back.isIntrinsic() && !callsHere(back, classifier_).has_value() &&\n', '                    if (!back.isIntrinsic() &&\n'),
 ('z42_constructors_run_back', THC, 'table->hasAppendingLinkage() ||\n', 'false ||\n'),
 ('z43_address_never_lost', THC, '            [[nodiscard]] bool unknown() const\n            {\n                return unknown_;', '            [[nodiscard]] bool unknown() const\n            {\n                return false;'),
 ('z44_address_kept_is_lost', THC, '(kept.keeps(*object) && followed.lost(*object, bytesOf(storage)))', '(kept.keeps(*object))'),
 ('z47_results_never_lead_back', THC, '                        .mayComeBack = call.getType()->isPointerTy() &&\n', '                        .mayComeBack = false && call.getType()->isPointerTy() &&\n'),
 ('z48_untold_writes_of_other_units_forgotten', THC, '                            (told->withinArray.contains(parameter) && !addWithin(*pointer)))\n                            addAround(*pointer);', '                            (told->withinArray.contains(parameter) && !addWithin(*pointer)))\n                            ;'),
 ('z49_unknown_code_reads_no_holder', THC, '                                if (runsCodeHoldersMayReach(*call))\n                                    unknown_ = true;', '                                if (false && runsCodeHoldersMayReach(*call))\n                                    unknown_ = true;'),
 ('z50_malloc_is_any_call', THC, 'return made == llvm::LibFunc_malloc || made == llvm::LibFunc_calloc ||\n                   made == llvm::LibFunc_aligned_alloc ||', 'return false ||'),
 ('z51_free_keeps', CLA, 'if (usedByRuntimeOnly(call, operand) || releasesMemory(call))', 'if (usedByRuntimeOnly(call, operand))'),
 ('z52_own_identifier_replaces_the_handle', THC, 'return writesHandle(footprints) && writesHandle(others);', 'return writesHandle(footprints);'),
 ('z53_own_handle_never_written', THC, 'return writesHandle(footprints) && writesHandle(others);', 'return false;'),
 ('z54_footprints_never_go_further', THC, '                    if (footprint.all.writesBeyondArray || footprint.handedOn ||\n                        (footprint.all.writesWholeObject && !addWithin(*pointer)))\n                        addAround(*pointer);', '                    if (footprint.all.writesBeyondArray || footprint.handedOn ||\n                        (footprint.all.writesWholeObject && !addWithin(*pointer)))\n                        ;'),
 ('z55_nothing_read_in_the_object_goes_on', THC, '                                if (!followed_.contains(&instruction))\n                                    readsBack_.push_back(&instruction);\n                                follow(instruction, at);', '                                if (!followed_.contains(&instruction))\n                                    readsBack_.push_back(&instruction);'),
 ('z56_copies_hold_nothing', THC, '                                    copied.insert(copy);\n                                    holdCopy(*copy->getRawDest(), moved);', '                                    copied.insert(copy);'),
 ('z57_program_returns_its_own_address_unseen', THC, '                            giveBack(*exit->getFunction(), at, pending);', '                            ;'),
]
LISTS = {'names': LIB, 'run': RUN, 'again': AGAIN}
