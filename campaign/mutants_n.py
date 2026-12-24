# The mutants of where the C++ library goes from an address it keeps, of where what it makes of pointers leads, of the
# objects that hold an address and are led to in turn, and of the places a function or a static pointer gives.
# Each: (name, source, old text, new text).
A = 'src/internal/analysis/'
CLA, THC, FOO = A + 'concurrency_symbol_classifier.cpp', A + 'thread_completion_analysis.cpp', A + 'parameter_footprints.cpp'
LED = [
 ('n01_library_stays_where_it_was', THC, """                    if (start == *at)
                    {
                        eachRecord(*type, start, layout_, add);
                        break;
                    }
                    add(*type, start);""", '                    (void)start;'),
 ('n02_no_base_past_the_start', THC, '                        eachRecord(*type, start, layout_, add);\n', '                        add(*type, start);\n'),
 ('n03_no_derived_class', THC, '                    add(*type, start);\n                }\n                return led;', '                }\n                return led;'),
 ('n04_every_class_named', THC, 'if (!name.empty() && ConcurrencySymbolClassifier::namesClass(callee, name))', 'if (!name.empty())'),
 ('n05_members_lead_nowhere', THC, 'ConcurrencySymbolClassifier::takesMember(callee))', 'false)'),
 ('n06_bytes_lead_nowhere', THC, 'ConcurrencySymbolClassifier::takesBytes(call, *operand) &&', 'false &&'),
 ('n07_no_note_of_the_owner', THC, 'record.getName().contains("enable_shared_from_this"))', 'false)'),
 ('n08_functions_run_back_unseen', THC, '                    code.addCalledUnseen(back);\n', '                    code.add(back);\n'),
 ('n09_program_gives_the_library_nothing', THC, """                    if (ConcurrencySymbolClassifier::isStandardLibrary(*into.call->getFunction()))
                        keepUnnamed(at);""", '                    ;'),
 ('n10_unnamed_records_trusted', THC, '                    if (!hasUnnamedRecord(*declared))\n', '                    if (true)\n'),
 ('n11_first_class_laid_out_alike', THC, '                        if (alike != nullptr)\n                            return nullptr;\n                        alike = type;', '                        if (alike == nullptr)\n                            alike = type;'),
 ('n12_no_class_laid_out_alike', THC, 'return record != nullptr ? classLaidOutAs(*record) : nullptr;', 'return nullptr;'),
 ('n13_padding_counts_as_a_field', THC, 'else if (!lies.isArrayTy() || !lies.getArrayElementType()->isIntegerTy(8))', 'else'),
 ('n14_string_text_kept_by_the_library', THC, """                                                       return leadsBack(holder) ||
                                                              !mayOverlap(own, bytes, holder.place,
                                                                          holder.bytes,
                                                                          holder.inLibrary);""", """                                                       return leadsBack(holder) ||
                                                              !mayOverlap(own, bytes, holder.place,
                                                                          holder.bytes);"""),
 ('n15_own_text_read_beside', THC, '/*own=*/false));', '/*own=*/true));'),
 ('n16_flags_beside_an_iterator_lose_it', THC, 'else if (!llvm::isa<llvm::ExtractValueInst>(user))', 'else'),
 ('n17_numbers_kept_in_memory', THC, """                            if (value->getType()->isIntegerTy() &&
                                !isPointerField(*store->getPointerOperand()))""", '                            if (false)'),
 ('n18_numbers_handed_to_the_library', THC, """                            if (value->getType()->isIntegerTy() && call->isArgOperand(&use) &&""", """                            if (false && call->isArgOperand(&use) &&"""),
 ('n19_destructors_at_exit_run_now', THC, """ ||
                    registersDestructor(*call))
                    continue;""", """)
                    continue;"""),
 ('n78_padding_allowed_everywhere', THC, 'type->isStructTy() ? pointerBytes() : 1;', 'pointerBytes();'),
 ('n79_lists_between_braces_kept', THC, '                        ConcurrencySymbolClassifier::takesBraces(call, operand) ||\n', ''),
]
LEADS = [
 ('n20_unknown_places_of_views_dropped', THC, '                unknown_ = unknown_ || !objects.has_value();\n', ''),
 ('n21_views_lead_nowhere', THC, """                        if (objects.has_value() || !ConcurrencySymbolClassifier::bytesViewed(
                                                        call, number, /*ofPointers=*/false)
                                                        .has_value())""", '                        if (false)'),
 ('n22_stores_through_the_library_lead_nowhere', THC, '                        keepIn(leads_.of(call), kept);\n', '                        ;\n'),
 ('n23_library_stores_lead_nowhere', THC, '                                keepIn(leads_.of(*store->getPointerOperand()), at);\n', ''),
 ('n24_code_of_other_units_gives_no_view', THC, """                if (runsCodeElsewhere(call))
                {
                    objects_.reset();
                    return;
                }""", ''),
 ('n25_program_gives_the_library_no_view', THC, '                    leadReturned(*function);\n            }', '                    ;\n            }'),
 ('n26_every_member_a_container_s', THC, 'ConcurrencySymbolClassifier::isContainerMember(*classifier_.directCallee(call));', 'true;'),
 ('n27_no_container', THC, 'ConcurrencySymbolClassifier::isContainerMember(*classifier_.directCallee(call));', 'false;'),
 ('n28_every_operand_led_to_alone', THC, 'leadContent(part, ConcurrencySymbolClassifier::leadsThere(call, operand));', 'leadContent(part, true);'),
 ('n29_content_of_every_operand', THC, 'leadContent(part, ConcurrencySymbolClassifier::leadsThere(call, operand));', 'leadContent(part, false);'),
 ('n30_kept_views_unchanged', THC, """                if (KeptAddresses(classifier_, nullptr, KeptAddresses::Counted::BesideReturns)
                        .keeps(object))""", '                if (false)'),
 ('n31_no_initial_view', THC, '                    lead(*global->getInitializer());\n', '                    ;\n'),
 ('n32_copied_views_unread', THC, '                                leadContent(*copy->getRawSource(), /*itself=*/false);\n', '                                ;\n'),
 ('n33_views_filled_by_calls_unread', THC, """                            else if (handed.parameter != nullptr)
                                pending.push_back(handed.parameter);
                            else if (!llvm::isa""", """                            else if (!llvm::isa"""),
 ('n34_views_filled_elsewhere_trusted', THC, """                                       classifier_.onlyReads(*call, call->getArgOperandNo(&use))))
                                objects_.reset();""", """                                       classifier_.onlyReads(*call, call->getArgOperandNo(&use))))
                                ;"""),
 ('n35_library_leaves_views_alone', THC, """                                if (!classifier_.onlyReads(*call, call->getArgOperandNo(&use)))
                                    leadMadeFrom(*call, call->getArgOperandNo(&use));""", ''),
 ('n36_unknown_functions_give_no_view', THC, """                    else if (callee == nullptr || callee->isDeclaration() ||
                             callee->isInterposable())
                        objects_.reset();""", """                    else if (callee == nullptr || callee->isDeclaration() ||
                             callee->isInterposable())
                        ;"""),
 ('n37_parameters_lead_nowhere', THC, """                                     }))
                        objects_.reset();
                    else
                        for (const CallInto& into : *calls)""", """                                     }))
                        ;
                    else
                        for (const CallInto& into : *calls)"""),
 ('n38_constants_hold_addresses', THC, '                        if (global == nullptr || !global->isConstant())\n', '                        if (true)\n'),
 ('n39_records_in_registers_only', THC, ' && llvm::isa<llvm::AllocaInst>(llvm::getUnderlyingObject(&part)));', ' && false);'),
 ('n40_elements_of_containers_lead_nowhere', THC, """                    else if (each.object == nullptr)
                        objects_.reset();""", """                    else if (each.object == nullptr)
                        continue;"""),
]
BEYOND = [
 ('n41_every_kept_holder_followed', THC, 'known->second = found != nullptr && !found->unknown() ? found : nullptr;', 'known->second = found;'),
 ('n42_no_kept_holder_followed', THC, '(isKept(*place.object, inLibrary) && beyond(place) == nullptr)));', 'isKept(*place.object, inLibrary)));'),
 ('n43_nothing_read_through_what_leads_to_a_holder', THC, """                        known != found->followed_.end())
                        for (const Distance at : known->second)""", """                        false)
                        for (const Distance at : known->second)"""),
 ('n44_library_stops_at_the_first_pointer', THC, 'if ((how == Read::Library || how == Read::PlainLibrary) &&', 'if (false &&'),
 ('n45_short_reads_beyond_lose_the_address', THC, """                if (bytes.has_value() && *bytes < pointerBytes())
                    return addresses;""", ''),
 ('n46_iterators_in_registers_lead_to_no_holder', THC, """                            given.merge(keepInLibrary(call, operand, at));
                        continue;""", """                            (void)at;
                        continue;"""),
 ('n47_unnamed_reads_reach_every_kept_holder', THC, '                    if (found == nullptr)\n                        return true;\n                    const auto known', '                    if (true)\n                        return true;\n                    const auto known'),
 ('n48_unnamed_reads_reach_no_kept_holder', THC, '                    if (found == nullptr)\n                        return true;\n                    const auto known', '                    if (found != nullptr)\n                        return false;\n                    if (found == nullptr)\n                        return true;\n                    const auto known'),
 ('n49_whole_holders_asked_about', THC, '? std::optional(bytesAskedAt(*place.offset, pointerBytes()))', '? std::optional<BytesAsked>{}'),
 ('n50_no_nested_object', THC, 'constexpr unsigned kMaxNested = 8;', 'constexpr unsigned kMaxNested = 1;'),
 ('n51_functions_give_no_place', THC, '((call != nullptr && collectPlacesGiven(', '((false && collectPlacesGiven('),
 ('n52_static_pointers_give_no_place', THC, '(read != nullptr && collectPlacesRead(', '(false && collectPlacesRead('),
 ('n53_parameters_of_another_call_skipped', THC, 'return parameter != nullptr && parameter->getParent() == callee;', 'return false && parameter->getParent() == callee;'),
 ('n54_static_pointers_changed_unseen', THC, '!from->hasInitializer() || !addressOnlyAccessed(*from))', '!from->hasInitializer())'),
 ('n55_first_value_of_a_static_pointer_forgotten', THC, """            return collectRootedPlaces(*from->getInitializer(), offset, callsInto, layout,
                                       depth + 1, others, places) &&""", '            return'),
]
NAMES = [
 ('n60_no_class_named', CLA, """                (at + name.size() == written.size() || !inWord(written[at + name.size()])))
                return true;""", """                (at + name.size() == written.size() || !inWord(written[at + name.size()])))
                return false;"""),
 ('n61_parts_of_names_count', CLA, '            if ((at == 0 || !inWord(written[at - 1])) &&\n', '            if (true || (at == 0 || !inWord(written[at - 1])) &&\n'),
 ('n62_no_member', CLA, 'return writtenName(function).find("::*") != std::string::npos;', 'return false;'),
 ('n63_no_bytes', CLA, 'return !type.empty() && (type.ends_with("char") || type == "std::byte") &&', 'return false && (type.ends_with("char") || type == "std::byte") &&'),
 ('n64_tied_references_of_no_size', CLA, '        if (told.has_value() && type.empty())\n', '        if (false)\n'),
 ('n65_tied_references_of_the_smallest', CLA, 'std::max(largest, size != kSizes.end()', 'std::max<std::uint64_t>(0, size != kSizes.end()'),
 ('n66_tied_pointers_are_plain', CLA, '!(ofPointers && each.ends_with("*"))))', '!each.ends_with("*")))'),
 ('n67_no_pointer_copied', CLA, """        if (!moved && !(type.has_value() && type->ends_with("*&")))
            return false;""", """        if (true)
            return false;"""),
 ('n68_every_pointer_copied', CLA, """        if (!moved && !(type.has_value() && type->ends_with("*&")))
            return false;""", """        if (!moved && !(type.has_value() && type->ends_with("*&")))
            return false;
        if (type.has_value())
            return true;"""),
 ('n69_classes_of_the_program_copy', CLA, "{ return element.ends_with('*') || isPlainData(element); });", '{ return !element.empty(); });'),
 ('n70_no_search', CLA, '            !kSearches.contains(nameOf(*callee)->base))\n            return false;', '            true)\n            return false;'),
 ('n71_code_of_the_program_compares', CLA, """        return types.size() == 1
                   ? leadsToPointers(nameOf(*callee)->context)
                   : (types.size() == 2 || types.size() == 3) && leadsToPointers(types.front());""", '        return !types.empty();'),
 ('n72_searches_with_an_order', CLA, '(types.size() == 2 || types.size() == 3) && leadsToPointers(types.front());', 'types.size() >= 2 && leadsToPointers(types.front());'),
 ('n73_consts_lead_on', CLA, """        return type.ends_with("*") || type.ends_with("&") ? !takesConst(call, operand)
                                                          : !isPlainData(type);""", '        return true;'),
 ('n74_smart_pointers_do_not_lead_on', CLA, 'if (type.empty() || leadsElsewhere(type) || type.contains("_ptr<") ||', 'if (type.empty() || leadsElsewhere(type) ||'),
 ('n75_tied_objects_lead_on', CLA, """type->ends_with(']') || base == "tie" || base == "ref";""", "type->ends_with(']');"),
 ('n77_pointers_are_what_they_lead_to', CLA, "typeHanded(call, *callee, operand).value_or(\"\").ends_with('*');", "false;"),
 ('n76_references_to_functions_forgotten', CLA, 'return type.contains("(*") || type.contains("(&)(") || type.contains("(&&)(");', 'return type.contains("(*");'),
]

LISTS = {'led': LED, 'leads': LEADS, 'beyond': BEYOND, 'names': NAMES}
