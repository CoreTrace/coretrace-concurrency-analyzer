# The mutants of round 19's last corrections: the C++ library held to the part it is handed, writes an index places,
# what a call names, and what another unit reaches. Each: (name, source, old text, new text).
A = 'src/internal/analysis/'
CLA, THC, TCA, PFP, IRU, SAC, IDX = A + 'concurrency_symbol_classifier.cpp', A + 'thread_completion_analysis.cpp', A + 'task_concurrency_analyzer.cpp', A + 'parameter_footprints.cpp', A + 'ir_utils.cpp', A + 'shared_access_collector.cpp', A + 'cross_tu/program_symbol_index.cpp'
LIB = [
 ('y01_library_is_unknown', CLA, "        return inStandardLibrary(name) &&\n", "        return false && inStandardLibrary(name) &&\n"),
 ('y02_threads_are_the_library_s', CLA, ' || name.contains("6thread") || name.contains("7jthread"))', ')'),
 ('y03_specializations_are_the_library_s', CLA, '               (definition == nullptr || definition->getFilename().contains("c++/"));', '               (definition == nullptr || true);'),
 ('y04_local_names_are_the_program_s', CLA, '        while (name.consume_front("Z"))\n            continue;\n', ''),
 ('y05_terminate_is_the_program_s', CLA, '        if (name == "__clang_call_terminate")\n            return true;\n', ''),
 ('y06_no_const', CLA, '            return type.ends_with(" const*") || type.ends_with(" const&");', '            return false;'),
 ('y07_every_parameter_const', CLA, '            return type.ends_with(" const*") || type.ends_with(" const&");', '            return true;'),
 ('y08_object_counted_as_a_parameter', CLA, 'types->second[operand - result - object]', 'types->second[operand - result]'),
 ('y09_streams_give_the_operand_back', CLA, 'name->base == "operator<<" || name->base == "operator>>"', 'false'),
 ('y10_results_of_the_library_apart', CLA, 'name.has_value() && (name->base == "operator<<" || name->base == "operator>>")', 'true'),
 ('y11_parts_always_apart', THC, '                { return !reaches(bytes, asked_->begin, asked_->end); };', '                { return true; };'),
 ('y12_parts_never_apart', THC, '                { return !reaches(bytes, asked_->begin, asked_->end); };', '                { return false; };'),
 ('y13_part_as_the_indexing_names_it', IRU, '        return bytes != 0 ? DesignatedObject{.begin = 0, .bytes = bytes}\n', '        return false ? DesignatedObject{.begin = 0, .bytes = bytes}\n'),
 ('y14_library_s_stores_followed', THC, '                            if (ConcurrencySymbolClassifier::isStandardLibrary(\n                                    *store->getFunction()))\n                                unknown_ = true;\n', ''),
 ('y15_library_calls_nothing_of_the_program', THC, '                    addCalledByLibrary(*function);\n', ''),
 ('y16_no_virtual_function_out_of_sight', THC, '                    addVirtual(/*ofTheLibrary=*/true);\n', '                    ;\n'),
 ('y17_every_virtual_function_out_of_sight', THC, 'if (ofTheLibrary && type != nullptr && !derivesFromStandardLibrary(*type))', 'if (false)'),
 ('y18_callables_hold_functions_seen', THC, '                    else if (function.getName().contains("8functionI"))\n                        add(nullptr);\n', ''),
 ('y19_nothing_written_past_what_the_library_hands', THC, '                    if (footprint.all.writesWholeObject || footprint.handedOn)\n                    {\n                        places.push_back({.place = function, .handedUnseen = true});\n                        continue;\n                    }\n', '                    continue;\n'),
 ('y20_callables_never_go_around', THC, 'const bool around = object != 0 && (range.begin < 0 || range.end > object);', 'const bool around = false;'),
 ('y21_race_analysis_trusts_the_library', SAC, '                if (callee != nullptr && root->region.hasKnownOffset &&\n                    ConcurrencySymbolClassifier::isStandardLibrary(*callee))\n', '                if (false)\n'),
]
ARRAY = [
 ('y30_index_leads_anywhere', THC, '                        picked.array = indexed != nullptr ? sizeOf(*indexed) : 0;', '                        picked.array = 0;'),
 ('y31_elements_forgotten', THC, '        if (element == 0 || within + reached > element || array % element != 0)', '        if (true)'),
 ('y32_wider_than_the_array_kept', THC, '                    if (width > picked.array)\n                        return false;\n', ''),
 ('y33_wider_than_the_walk_kept', THC, '                    if (width > (array.has_value() ? array->bytes : element))\n                        return false;\n', ''),
 ('y34_before_an_element_kept', THC, '        if (within < 0)\n            return {.offset = offset};\n', ''),
 ('y35_moves_forgotten', THC, '                const bool moved = moved_.at(choice);', '                const bool moved = false && moved_.at(choice);'),
 ('y36_first_side_only', THC, '                    sides = {select->getTrueValue(), select->getFalseValue()};', '                    sides = {select->getTrueValue()};'),
 ('y37_next_element_forgotten', THC, 'round <= near + 1 && round < static_cast<std::int64_t>(written.times)', 'round <= near && round < static_cast<std::int64_t>(written.times)'),
 ('y38_element_of_the_handle_forgotten', THC, '            for (std::int64_t round = near;', '            for (std::int64_t round = near + 1;'),
 ('y39_picked_held_certain', THC, '                    { return !written.isPicked && overlapsAt(written, handed->second, bytes); });', '                    { return overlapsAt(written, handed->second, bytes); });'),
 ('y40_fills_of_any_length_end_in_the_field', THC, '                            if (length != nullptr)\n                            {\n                                addWritten(*pointer, length->getZExtValue());\n                                continue;\n                            }\n', ''),
 ('y41_writes_in_an_array_taken_for_the_whole', PFP, '                extent.writesBeyondArray || (kind == AccessKind::Write && !withinArray);', '                extent.writesBeyondArray || kind == AccessKind::Write;'),
 ('y42_whole_writes_taken_for_an_array', PFP, '                extent.writesBeyondArray || (kind == AccessKind::Write && !withinArray);', '                extent.writesBeyondArray;'),
 ('y43_elements_of_a_handed_pool_anywhere', PFP, '                if (!heldToTheLanguage_ || reach != Reach::IntoObject || past < 0)', '                if (true)'),
 ('y44_elements_past_a_call_anywhere', PFP, '                    if (touchElementsThroughCallee(pointer, reach, callee))\n                        return;\n', ''),
 ('y45_address_of_an_element_anywhere', THC, '                                for (const Distance picked : elementsPicked(*step))\n                                    pending.emplace_back(user, picked);', '                                pending.emplace_back(user, std::nullopt);'),
 ('y46_no_pointer_past_the_object', THC, '(*at < 0 || *at > *size_)', '(*at < 0 || *at >= *size_)'),
 ('y47_constants_written', THC, ' &&\n                       !(global != nullptr && global->isConstant());', ';'),
]
CALLS = [
 ('y60_parameter_kept_is_a_yes', THC, '                    if (alias == Alias::AskCallers ||\n', '                    if (alias == Alias::AskCallers || false &&\n'),
 ('y61_no_call_in_sight_is_a_no', TCA, '                    (calls->empty() &&\n', '                    (false && calls->empty() &&\n'),
 ('y62_visible_objects_as_static_ones', THC, '                               (!fromKnownCode || keptElsewhere(*global, globals))', '                               false'),
 ('y63_other_units_keep_nothing', THC, '                               (!fromKnownCode || keptElsewhere(*global, globals))', '                               !fromKnownCode'),
 ('y64_visible_objects_anywhere', THC, '                               (!fromKnownCode || keptElsewhere(*global, globals))', '                               true'),
 ('y65_own_unit_keeps_for_others', IDX, '            if (keepers.size() > (keepers.contains(unit) ? 1U : 0U))', '            if (!keepers.empty())'),
 ('y66_pointers_of_other_units_forgotten', THC, '            if (written->pastPointers)\n                places.push_back(PlaceWritten{.place = &function, .handedUnseen = true});\n', ''),
 ('y67_pointers_of_other_units_anywhere', THC, '            if (written->pastPointers)\n                places.push_back(PlaceWritten{.place = &function, .handedUnseen = true});\n', '            if (written->pastPointers)\n                return false;\n'),
 ('y68_other_units_arrays_forgotten', THC, '                written.withinArray.insert(parameter.getArgNo());\n', '                ;\n'),
 ('y69_library_s_own_writes_told', THC, '            else if (ConcurrencySymbolClassifier::isStandardLibrary(*runs))\n                library.add(runs);\n', ''),
 ('y70_program_s_code_run_by_the_library_untold', THC, '        while (const llvm::Function* runs = library.next())\n            written.calls.insert(runs->getGlobalIdentifier());\n', ''),
 ('y71_exceptions_are_any_object', THC, ' ||\n                   (callee != nullptr && callee->getName() == "__cxa_allocate_exception");', ';'),
]
ALL = LIB + ARRAY + CALLS
LISTS = {'lib': LIB, 'array': ARRAY, 'calls': CALLS}
def check(tree):
    return [(n, open(f'{tree}/{f}').read().count(old)) for n, f, old, new in ALL if open(f'{tree}/{f}').read().count(old) != 1]
if __name__ == '__main__':
    import sys
    wrong = check(sys.argv[1]); print(len(ALL), 'mutants;', len(wrong), 'do not stand once')
    for w in wrong: print('', w)
