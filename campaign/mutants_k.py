# The mutants of what the C++ library keeps of an address, and of what the names of its functions tell of the operands.
# Each: (name, source, old text, new text).
A = 'src/internal/analysis/'
CLA, THC, FOO = A + 'concurrency_symbol_classifier.cpp', A + 'thread_completion_analysis.cpp', A + 'parameter_footprints.cpp'
TYPES = [
 ('k01_no_const', CLA, 'return type.has_value() && (type->ends_with(" const*") || type->ends_with(" const&"));', 'return false;'),
 ('k02_every_reference_a_const', CLA, 'type->ends_with(" const&"));', 'type->ends_with("&"));'),
 ('k03_getters_write', CLA, '''            return takesConst(call, operand) ||
                   (name.has_value() && name->base == "get" && !name->context.ends_with('>'));''', '            return takesConst(call, operand);'),
 ('k04_members_named_get_read_only', CLA, ''' && !name->context.ends_with('>'));
        }''', ''');
        }'''),
 ('k05_no_view', CLA, 'return type.has_value() ? isView(*type) : llvm::any_of(name->parameters, isView);', 'return false;'),
 ('k06_no_references_held', CLA, 'return (holdsReferences(type) || leadsElsewhere(type)) && counts(type);', 'return leadsElsewhere(type) && counts(type);'),
 ('k07_views_write_nothing_themselves', CLA, '''            return (holdsReferences(context) || context.contains("insert_iterator<") ||
                    context.contains("atomic_ref<")) &&
                   counts(context);''', '            return false;'),
 ('k08_members_of_containers_write_where_iterators_lead', CLA, '''            (context.ends_with(">") || name->base.starts_with("operator")))
            return false;''', '''            name->base.starts_with("operator"))
            return false;'''),
 ('k09_operators_write_where_iterators_lead', CLA, '''            (context.ends_with(">") || name->base.starts_with("operator")))
            return false;''', '''            context.ends_with(">"))
            return false;'''),
 ('k10_function_objects_write_nothing', CLA, 'if (name->base != "operator()" &&\n', 'if (true &&\n'),
 ('k11_lists_of_pointers_lead_to_handles', CLA, '{ return !besidePointers || !leadsToPointers(type); };', '{ return true; };'),
 ('k12_wrapped_pointers_unchecked', CLA, 'if (!wrapped.ends_with("**") && !wrapped.ends_with("* const*"))', 'if (false)'),
 ('k13_views_of_numbers_of_one_byte', CLA, 'return size != kSizes.end() ? std::optional(size->second) : std::nullopt;', 'return size != kSizes.end() ? std::optional<std::uint64_t>(1) : std::nullopt;'),
 ('k14_views_of_numbers_of_no_size', CLA, 'return size != kSizes.end() ? std::optional(size->second) : std::nullopt;', 'return std::nullopt;'),
 ('k15_records_viewed_as_their_first_field', CLA, '''                view.ends_with("insert_iterator"))
                return std::nullopt;''', '''                view.ends_with("insert_iterator"))
                ;'''),
 ('k16_pointers_are_plain_data', CLA, 'return type.find_first_of("*(&") == llvm::StringRef::npos &&\n', 'return type.find_first_of("(&") == llvm::StringRef::npos &&\n'),
 ('k17_nothing_works_on_plain_data', CLA, '''                answer->second =
                    isPlainData(name->context) && llvm::all_of(name->parameters, isPlainData);''', '                answer->second = false;'),
 ('k18_everything_works_on_plain_data', CLA, '''                answer->second =
                    isPlainData(name->context) && llvm::all_of(name->parameters, isPlainData);''', '                answer->second = true;'),
 ('k19_empty_classes_take_an_operand', CLA, '                if (missing && isHandedByParts(type) && !leadsElsewhere(type))\n                    continue;\n', ''),
 ('k20_operands_not_counted', CLA, 'return object <= 1 && at == handed ? found : std::nullopt;', 'return found;'),
 ('k21_no_object_made', CLA, 'if (operand != 0 || call.hasStructRetAttr())\n            return operand == 0;', 'if (operand != 0 || call.hasStructRetAttr())\n            return false;'),
 ('k22_constructors_read_what_was_there', CLA, 'return callee != nullptr && nameOf(*callee).has_value() && nameOf(*callee)->constructor;', 'return false;'),
 ('k23_function_pointers_are_records', CLA, '''                   type.find("(*") == std::string_view::npos &&
''', ''),
]
KEEPS = [
 ('k30_consts_change_a_local', THC, '''                    (call == nullptr || !call->isArgOperand(&use) ||
                     !ConcurrencySymbolClassifier::takesConst(*call, call->getArgOperandNo(&use))))
                    return std::nullopt;''', '                    true)\n                    return std::nullopt;'),
 ('k31_calls_leave_a_local_alone', THC, '''                    (call == nullptr || !call->isArgOperand(&use) ||
                     !ConcurrencySymbolClassifier::takesConst(*call, call->getArgOperandNo(&use))))
                    return std::nullopt;''', '                    call == nullptr)\n                    return std::nullopt;'),
 ('k32_what_comes_back_forgotten', THC, '                            givenBack_.insert(&root);\n', ''),
 ('k33_the_program_keeps_nothing_given_back', THC, 'if ((back && !call.use_empty() && !handsWhole(call, use, root) &&', 'if ((false && !call.use_empty() && !handsWhole(call, use, root) &&'),
 ('k34_a_part_is_the_whole', THC, '''                return call.getParamDereferenceableBytes(call.getArgOperandNo(&use)) ==
                       call.getModule()->getDataLayout().getTypeStoreSize(type);''', '                return type != nullptr;'),
 ('k35_no_part_is_the_whole', THC, '''                return call.getParamDereferenceableBytes(call.getArgOperandNo(&use)) ==
                       call.getModule()->getDataLayout().getTypeStoreSize(type);''', '                return type == nullptr;'),
 ('k36_nothing_hidden', THC, 'hidden_ = grew_ = true;', ';'),
 ('k37_hidden_holders_overlap_nothing', THC, 'return hidden_ && read.object != nullptr &&', 'return false && read.object != nullptr &&'),
 ('k38_every_holder_hidden', THC, 'return hidden_ && read.object != nullptr &&', 'return read.object != nullptr &&'),
 ('k39_operands_hold_nothing', THC, '''                        keep(place, part.has_value() ? std::optional(part->bytes) : std::nullopt,
                             at,
                             /*inLibrary=*/true);''', '                        ;'),
 ('k40_records_by_value_hold_addresses', THC, ''' ||
                        ConcurrencySymbolClassifier::takesRecord(call, number, /*ifNotTold=*/false))
                        continue;
                    any = true;''', ''')
                        continue;
                    any = true;'''),
 ('k41_numbers_nowhere_named_hold_addresses', THC, '                        if (place.object == nullptr && plain)\n                            continue;\n', ''),
 ('k42_numbers_hold_no_address', THC, 'if (place.object == nullptr && plain)', 'if (plain)'),
 ('k43_first_distance_past_a_call_only', THC, 'if (leading_.emplace(giving, at).second)', 'if (leading_.emplace(giving, std::nullopt).second)'),
 ('k44_nothing_kept_out_of_sight', THC, 'unknown_ || (handed.mayBeKept && !keepInOperands(call, operand, kept));', 'unknown_;'),
 ('k45_pointers_stay_in_place', THC, 'return types.empty() || !asked_.has_value() ||\n', 'return false && (types.empty() || !asked_.has_value()) ||\n'),
 ('k46_an_array_is_no_range', THC, 'return type->isArrayTy() && start <= asked_->begin &&', 'return false && start <= asked_->begin &&'),
 ('k47_a_union_tells_its_types', THC, '                        record->getName().starts_with("union."))\n                        return {};', '                        record->getName().starts_with("union."))\n                        ;'),
 ('k48_references_lead_anywhere', THC, 'else if (mayGiveReference(call, at))', 'else'),
 ('k49_references_of_that_very_size', THC, '''                                                std::max(size, bytes) - std::min(size, bytes) <
                                                    pointerBytes()) ||''', '''                                                size == bytes) ||'''),
 ('k50_bytes_hold_nothing_else', THC, '''                                               (type->isArrayTy() &&
                                                type->getArrayElementType()->isIntegerTy(8));''', '                                               false;'),
 ('k51_no_allocation_has_a_type', THC, '                        invariantValue(step->getPointerOperand()) == &object_)\n                        return step->getSourceElementType();', '                        invariantValue(step->getPointerOperand()) == &object_)\n                        return nullptr;'),
 ('k52_plain_data_read_nowhere_named', THC, 'const Read how = plain ? Read::PlainLibrary : Read::Library;', 'const Read how = Read::Library;'),
 ('k53_its_own_places_hide_the_rest', THC, '''bytes.has_value() && keepsOnlyItsOwn(*argument, *bytes)
                                                 ? addressesReadBeside(*argument, bytes, how)''', '''bytes.has_value() && keepsOnlyItsOwn(*argument, *bytes)
                                                 ? std::set<Distance>{}'''),
 ('k54_nothing_thrown_by_the_library', THC, '                                        follow(*call, at);\n                                if (runsCodeHoldersMayReach(*call))', '                                        (void)at;\n                                if (runsCodeHoldersMayReach(*call))'),
 ('k55_bits_cast_are_numbers', THC, '            if (function.getName().contains("bit_cast"))\n                return false;\n', ''),
 ('k56_any_address_made_a_number', THC, '                                 isIteratorHandedOn(*user))', '                                 llvm::isa<llvm::PtrToIntInst>(user))'),
 ('k57_no_iterator_made_a_number', THC, '                                 isIteratorHandedOn(*user))', '                                 false)'),
 ('k58_updates_leave_the_address', THC, '                                if (update->getOperation() != llvm::AtomicRMWInst::Xchg &&', '                                if (false &&'),
 ('k59_copies_of_library_memory_lost', THC, 'holdCopy(target, moved, at, /*inLibrary=*/!asNumber);', ';'),
 ('k60_no_number_copied', THC, 'holdCopy(target, moved, at, /*inLibrary=*/!asNumber);', 'holdCopy(target, moved, at, /*inLibrary=*/true);'),
 ('k61_registered_destructors_read_elsewhere', THC, '''                                      (destroys != nullptr &&
                                       ConcurrencySymbolClassifier::isStandardLibrary(*destroys));''', '                                      (destroys != nullptr && false);'),
 ('k62_views_write_nothing', THC, '''                    if (kind == CallKind::Unknown &&
                        ConcurrencySymbolClassifier::takesView(*call, operand,
                                                               /*besidePointers=*/true))''', '                    if (false)'),
 ('k63_views_write_anywhere', THC, '.bytes = ConcurrencySymbolClassifier::bytesViewed(*call, operand),', '.bytes = std::nullopt,'),
 ('k64_iterators_written_as_pointers', THC, ''' ||
                        // An iterator, handed in a register.
                        ConcurrencySymbolClassifier::takesRecord(*call, operand,
                                                                 /*ifNotTold=*/false))''', ')'),
 ('k65_library_functions_give_their_operand', THC, '                return known == followed_.end() ? given({}) : given(known->second);', '                return known == followed_.end() ? given(library_) : given(known->second);'),
 ('k66_no_function_called_back_with_addresses', THC, '                        if (keptByLibrary() && mayBeCalledByLibrary(function))', '                        if (false && mayBeCalledByLibrary(function))'),
 ('k67_choices_past_a_parameter_anywhere', FOO, 'return places.has_value() && llvm::all_of(*places, [this](const PointedPlace& place)', 'return false && llvm::all_of(*places, [this](const PointedPlace& place)'),
 ('k68_a_choice_of_anything_past_a_parameter', FOO, 'return places.has_value() && llvm::all_of(*places, [this](const PointedPlace& place)', 'return places.has_value() && llvm::any_of(*places, [this](const PointedPlace& place)'),
 ('k69_kept_addresses_read_back_past_a_join', THC, '!holders->unknown() && !holders->keptByLibrary() &&', '!holders->unknown() &&'),
]
BRACES = [
 ('k70_braces_keep_the_address', THC, 'list != nullptr && counted_ != Counted::All &&', 'false && counted_ != Counted::All &&'),
 ('k71_braces_lead_nowhere', THC, '                for (const llvm::AllocaInst* list : keptOf(*place.object, inLibrary).braces)', '                for (const llvm::AllocaInst* list : std::vector<const llvm::AllocaInst*>{})'),
 ('k72_braces_of_the_library_counted', THC, '''                                !ConcurrencySymbolClassifier::isStandardLibrary(
                                    *store->getFunction()))
                            {
                                braces_.insert(list);''', '''                                true)
                            {
                                braces_.insert(list);'''),
 ('k73_views_take_one_register', CLA, 'const std::size_t taken = more && isPointerAndSize(type) ? 2 : 1;', 'const std::size_t taken = 1;'),
 ('k74_templates_arguments_unread', 'src/internal/analysis/ir_utils.cpp', '                    type = withArguments(type, splitList(after.substr(open + 1)));', '                    ;'),
 ('k75_references_to_references', 'src/internal/analysis/ir_utils.cpp', '                    told.resize(told.size() - twice.size() + 1);', '                    ;'),
]
LISTS = {'types': TYPES, 'keeps': KEEPS, 'braces': BRACES}
