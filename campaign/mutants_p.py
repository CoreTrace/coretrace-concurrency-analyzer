# The mutants of what changed since the last version checked, and those of the lists before that no longer apply as written.
CLA, THC, IRU = ('src/internal/analysis/' + f for f in ('concurrency_symbol_classifier.cpp', 'thread_completion_analysis.cpp', 'ir_utils.cpp'))
NAMES = [
 ('p01_replaced_packs_unread', IRU, 'name.replace(at, kReplaced.size(), "4pack");', 'name.replace(at, kReplaced.size(), "_PACK_");'),
 ('p02_packs_of_aliases_unread', IRU, 'name.erase(at, name.find_first_not_of("0123456789", at) - at);', ';'),
 ('p03_replaced_packs_take_no_number', IRU, 'name.replace(at, kReplaced.size(), "4pack");', 'name.replace(at, kReplaced.size(), "v");'),
 ('p04_variants_of_darwin_unread', THC, "llvm::StringRef name = function.getName().split('$').first;", 'llvm::StringRef name = function.getName();'),
 ('p05_variants_of_darwin_unread_there', CLA, "name.starts_with(\"_Z\") ? stripAbiTags(name) : name.split('$').first.str();", 'name.starts_with("_Z") ? stripAbiTags(name) : name.str();'),
 ('p06_functions_llvm_does_not_know_run_anything', THC, '                    kOthers.contains(std::string_view(each)) ||\n', ''),
 ('p07_no_class_of_the_program', CLA, 'answer->second = tellsOfTheLibrary(writtenName(function));', 'answer->second = true;'),
 ('p08_always_a_class_of_the_program', CLA, 'answer->second = tellsOfTheLibrary(writtenName(function));', 'answer->second = false;'),
 ('p09_no_class_named', CLA, 'return writtenName(function).find(name) != std::string::npos;', 'return false;'),
 ('p10_no_count_stored', CLA, "!mayConvertBy('n', *call.getArgOperand(listed->parameters - 1));", 'true;'),
 ('p11_printed_addresses_unread', CLA, "mayConvertBy('p', *call.getArgOperand(listed->parameters - 1)))\n            return false;", "mayConvertBy('p', *call.getArgOperand(listed->parameters - 1)))\n            ;"),
 ('p12_every_address_printed_lost', CLA, "            mayConvertBy('p', *call.getArgOperand(listed->parameters - 1)))\n            return false;", '            true)\n            return false;'),
]
VIEWS = [
 ('p20_no_view_of_numbers', CLA, '        return isNumber(\n            type.take_until(', '        return false && isNumber(\n            type.take_until('),
 ('p21_records_viewed_as_their_first_field', CLA, '                view.ends_with("insert_iterator"))\n                return false;', '                view.ends_with("insert_iterator"))\n                ;'),
 ('p22_tied_pointers_are_plain', CLA, 'return each.consume_back("&") &&\n                                           (isNumber(each) || (orPointers && each.ends_with("*")));', 'return each.consume_back("&") &&\n                                           (isNumber(each) || each.ends_with("*"));'),
 ('p23_tied_values_are_references', CLA, 'return each.consume_back("&") &&\n                                           (isNumber(each)', 'each.consume_back("&");\n                                    return\n                                           (isNumber(each)'),
 ('p24_views_write_anywhere', THC, '? std::optional<std::uint64_t>(1)\n                                                       : std::nullopt,', '? std::optional<std::uint64_t>()\n                                                       : std::nullopt,'),
 ('p25_views_of_numbers_lead_nowhere', THC, 'if (objects.has_value() || !ConcurrencySymbolClassifier::viewsNumbers(\n                                                       call, number, /*orPointers=*/false))', 'if (false)'),
 ('p26_classes_of_the_program_copy', CLA, "{ return element.ends_with('*') || tellsOfTheLibrary(element); });", '{ return !element.empty(); });'),
 ('p27_pointers_are_what_they_lead_to', CLA, "typeHanded(call, *callee, operand).value_or(\"\").ends_with('*');", 'false;'),
]
RUNS = [
 ('p30_no_coroutine_goes_on', THC, 'if (name.contains("coroutine_handleI"))\n                return name.contains("6resume") || name.contains("7destroy") ||\n                       name.contains("Ecl");', ''),
 ('p31_the_runtime_keeps_nothing', THC, '            code.addKeptByRuntime();\n', ''),
 ('p32_no_destructor_of_a_key', THC, 'return name == "pthread_key_create" ||', 'return false ||'),
 ('p33_no_new_handler', THC, '(name.contains("set_new_handler") ||', '(false ||'),
 ('p34_no_callback_of_a_stream', THC, 'name.contains("register_callback")));', 'false));'),
]
HOLD = [
 ('p40_operands_hold_nothing', THC, '                            keep(place,\n                                 part.has_value() ? std::optional(part->bytes) : std::nullopt, at,\n                                 /*inLibrary=*/true);', '                            ;'),
 ('p41_unnamed_operands_hold_nothing', THC, '                    if (!named)\n                        keepIn(leads_.of(*other), at);', ''),
 ('p42_its_own_places_hide_the_rest', THC, '? addressesReadBeside(*argument, bytes, Read::Library)', '? std::set<Distance>{}'),
 ('p43_library_stops_at_the_first_pointer', THC, 'if (how == Read::Library && value.getType()->isPointerTy() &&', 'if (false &&'),
 ('p44_numbers_kept_in_memory', THC, 'if (value->getType()->isIntegerTy() &&\n                                !holdsPointer(*store->getPointerOperand()))', 'if (false)'),
 ('p45_only_fields_hold_pointers', THC, '                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(&place))\n                    return global->getValueType();\n', ''),
 ('p46_no_number_in_a_record', THC, 'return record != nullptr && laysOut(*type, *record);', 'return false && record != nullptr && laysOut(*type, *record);'),
 ('p47_unions_lay_out_records', THC, 'return record != nullptr && laysOut(*type, *record);', 'return record != nullptr;'),
 ('p48_records_looked_for_in_unions', THC, '                        !(own->hasName() && own->getName().starts_with("union.")) &&\n', ''),
 ('p49_arrays_hold_no_bytes_copied', THC, 'if (inBytes_ || !from->isArrayTy())', 'if (!from->isArrayTy())'),
 ('p50_arrays_hold_bytes', THC, 'if (inBytes_ || !from->isArrayTy())', 'if (true || !from->isArrayTy())'),
 ('p51_first_fields_lie_anywhere', THC, 'return record != nullptr && (array != nullptr ? type == array : isNumber(*type))', 'return false && (array != nullptr ? type == array : isNumber(*type))'),
 ('p52_any_field_is_a_number', THC, 'return bytes < pointerBytes() && type.isSingleValueType() &&\n                           layout_.getTypeStoreSize(&type) == bytes;', 'return type.isSingleValueType();'),
 ('p53_exchanges_give_nothing_back', THC, '                                place = exchange->getPointerOperand();\n', ''),
 ('p54_addresses_stored_aside_whole', THC, '                if (!holdsPointer(target))\n                    grew_ = !std::exchange(inBytes_, true) || grew_;\n', ''),
 ('p55_texts_hold_addresses', THC, 'if (library && !standard && backHere && worksOnText(*callee))', 'if (false)'),
 ('p56_every_function_works_on_texts', THC, 'return name.contains("str") || name.contains("print") || name.contains("puts");', 'return !name.empty();'),
 ('p57_what_is_given_back_kept', THC, '                if (returnsWhatItIsHanded(function))\n                    return;\n', ''),
 ('p58_what_is_given_back_forgotten', THC, '                    if (handed.mayComeBack)\n                        pending.emplace_back(&call, at);\n', ''),
 ('p59_the_library_keeps_what_it_destroys', THC, 'if (runs != nullptr && ConcurrencySymbolClassifier::isStandardLibrary(*runs))\n                    return {.mayBeKept = false};', ''),
]
LISTS = {'names': NAMES, 'views': VIEWS, 'runs': RUNS, 'hold': HOLD}
