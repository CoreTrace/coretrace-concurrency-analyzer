// SPDX-License-Identifier: Apache-2.0
// Round 19 oracle: runs the functions of an IR file in an interpreter and holds what blockRuns,
// invariantCondition and constantInCall state of them against what the runs do.
//   - a block runs at most `runs` times in a run of its function;
//   - once it has, no test given with the bound stays in its cycle;
//   - branches of equal keys go the same way throughout a run;
//   - constantInCall(value, call) is the value in every run that call makes.
// Functions named g* are only run by the calls of the others: they are counted with those calls.
#include "internal/analysis/ir_utils.hpp"
#include "internal/ir_loader.hpp"
#include <llvm/ADT/STLExtras.h>
#include <llvm/Analysis/CycleAnalysis.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>

namespace analysis = ctrace::concurrency::internal::analysis;
namespace
{
    struct Stop
    {
        const char* why;
    };
    struct Value
    {
        llvm::APInt bits{32, 0};
        int slot = -1;
        std::int64_t offset = 0;
    };
    struct Facts
    {
        llvm::DominatorTree dominators;
        llvm::CycleInfo cycles;
        std::map<const llvm::BasicBlock*, std::optional<analysis::BlockRuns>> runs;
        std::vector<std::pair<const llvm::BranchInst*, unsigned>> keys;
        std::map<std::pair<const llvm::Value*, const llvm::CallBase*>, const llvm::ConstantInt*> fixed;
    };
    std::map<const llvm::Function*, Facts> facts;
    std::set<std::string> failures;
    std::mt19937 random_;
    unsigned long bounded = 0, tight = 0, unbounded = 0, tests = 0, keyed = 0, folded = 0, runsMade = 0, merged = 0;
    std::map<const llvm::BasicBlock*, unsigned> mostSeen;
    unsigned used = 0, mostUsed = 0;

    void fail(const llvm::Function& function, const std::string& what)
    {
        failures.insert(function.getName().str() + ": " + what);
    }

    /// `constantInCall`, whether it takes the call by pointer or, as before round 19, by reference.
    template <class Call>
    const llvm::Constant* constantGiven(const llvm::Value& value, const Call* call,
                                        const llvm::DominatorTree& dominators,
                                        const llvm::DataLayout& layout)
    {
        if constexpr (requires { analysis::constantInCall(value, call, dominators, layout); })
            return analysis::constantInCall(value, call, dominators, layout);
        else
            return call != nullptr ? analysis::constantInCall(value, *call, dominators, layout) : nullptr;
    }

    /// `pastMerge`, or `next` before the add-on.
    template <class Block>
    const llvm::BasicBlock* leadsTo(const Block& from, const Block& next)
    {
        using namespace analysis;
        if constexpr (requires { pastMerge(from, next); })
            return pastMerge(from, next);
        else
            return &next;
    }

    /// The ways a test ended takes no more, as the analysis closes them: to a block of its cycle.
    std::vector<std::pair<const llvm::BasicBlock*, const llvm::BasicBlock*>>
    closedBy(const std::pair<const llvm::BasicBlock*, const llvm::Cycle*>& test)
    {
        std::vector<std::pair<const llvm::BasicBlock*, const llvm::BasicBlock*>> ways;
        for (const llvm::BasicBlock* next : llvm::successors(test.first))
            if (test.second->contains(leadsTo(*test.first, *next)))
                ways.emplace_back(test.first, next);
        return ways;
    }

    struct Machine
    {
        std::vector<std::vector<std::uint8_t>> slots;
        std::map<int, Value> pointers;
        std::map<const llvm::Value*, Value> globals;
        unsigned steps = 0;
        const llvm::DataLayout& layout;

        Value run(const llvm::Function& function, const std::vector<Value>& arguments,
                  const llvm::CallBase* call)
        {
            ++runsMade;
            const Facts& known = facts.at(&function);
            std::map<const llvm::Value*, Value> values;
            for (const llvm::Argument& argument : function.args())
                values[&argument] = arguments[argument.getArgNo()];
            std::map<const llvm::BasicBlock*, unsigned> count;
            std::map<unsigned, bool> held;
            // The ways closed for good, by the block whose runs ended their tests.
            std::map<std::pair<const llvm::BasicBlock*, const llvm::BasicBlock*>, const llvm::BasicBlock*> ended;
            const auto get = [&](const llvm::Value* value) -> Value
            {
                if (const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(value))
                    return Value{.bits = constant->getValue()};
                if (const auto* global = llvm::dyn_cast<llvm::GlobalVariable>(value))
                {
                    const auto [at, added] = globals.try_emplace(global);
                    if (added)
                    {
                        slots.emplace_back(layout.getTypeAllocSize(global->getValueType()), 0);
                        at->second.slot = static_cast<int>(slots.size()) - 1;
                        if (const auto* first = llvm::dyn_cast_or_null<llvm::ConstantInt>(
                                global->hasInitializer() ? global->getInitializer() : nullptr))
                            for (unsigned byte = 0; byte < slots.back().size(); ++byte)
                                slots.back()[byte] = static_cast<std::uint8_t>(
                                    first->getValue().extractBitsAsZExtValue(8, byte * 8));
                    }
                    return at->second;
                }
                const auto at = values.find(value);
                if (at == values.end())
                    throw Stop{"operand"};
                return at->second;
            };
            // Where the merge entered last leads, as `pastMerge` tells.
            const llvm::BasicBlock* due = nullptr;
            const auto go = [&](const llvm::BasicBlock* from, const llvm::BasicBlock* to)
            {
                if (due != nullptr && due != to)
                    fail(function, "past " + from->getName().str() + " comes " + to->getName().str() +
                                       " and not " + due->getName().str());
                const llvm::BasicBlock* past = leadsTo(*from, *to);
                due = past == to ? nullptr : past;
                merged += due != nullptr;
                if (const auto by = ended.find({from, to}); by != ended.end())
                    fail(function, "way " + from->getName().str() + " to " + to->getName().str() +
                                       " taken past the last run of " + by->second->getName().str());
            };
            const llvm::BasicBlock* previous = nullptr;
            const llvm::BasicBlock* block = &function.getEntryBlock();
            while (true)
            {
                const unsigned times = ++count[block];
                mostSeen[block] = std::max(mostSeen[block], times);
                if (const auto& bound = known.runs.at(block); bound.has_value())
                {
                    if (times > bound->runs)
                        fail(function, "block " + block->getName().str() + " runs " +
                                           std::to_string(times) + " times, bound " +
                                           std::to_string(bound->runs));
                    if (times == bound->runs)
                        for (const auto& test : bound->tests)
                            for (const auto& way : closedBy(test))
                                ended.emplace(way, block);
                }
                const llvm::BasicBlock* next = nullptr;
                std::map<const llvm::Value*, Value> incoming;
                for (const llvm::PHINode& phi : block->phis())
                    incoming[&phi] = get(phi.getIncomingValueForBlock(previous));
                for (auto& [phi, value] : incoming)
                    values[phi] = value;
                for (const llvm::Instruction& instruction : *block)
                {
                    if (llvm::isa<llvm::PHINode>(instruction) || llvm::isa<llvm::DbgInfoIntrinsic>(instruction))
                        continue;
                    if (++steps > 20000)
                        throw Stop{"steps"};
                    Value result;
                    if (const auto* local = llvm::dyn_cast<llvm::AllocaInst>(&instruction))
                    {
                        slots.emplace_back(layout.getTypeAllocSize(local->getAllocatedType()), 0xAA);
                        result.slot = static_cast<int>(slots.size()) - 1;
                    }
                    else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction))
                    {
                        const Value to = get(store->getPointerOperand());
                        const Value from = get(store->getValueOperand());
                        if (store->getValueOperand()->getType()->isPointerTy())
                        {
                            pointers[to.slot] = from;
                            continue;
                        }
                        const unsigned size = layout.getTypeStoreSize(store->getValueOperand()->getType());
                        const llvm::APInt wide = from.bits.zext(std::max(64U, from.bits.getBitWidth()));
                        for (unsigned byte = 0; byte < size; ++byte)
                            slots[to.slot].at(to.offset + byte) =
                                static_cast<std::uint8_t>(wide.extractBitsAsZExtValue(8, byte * 8));
                        continue;
                    }
                    else if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction))
                    {
                        const Value from = get(load->getPointerOperand());
                        if (load->getType()->isPointerTy())
                        {
                            values[&instruction] = pointers[from.slot];
                            continue;
                        }
                        const unsigned size = layout.getTypeStoreSize(load->getType());
                        llvm::APInt wide(64, 0);
                        for (unsigned byte = 0; byte < size; ++byte)
                            wide |= llvm::APInt(64, slots[from.slot].at(from.offset + byte)) << (byte * 8);
                        result.bits = wide.trunc(load->getType()->getIntegerBitWidth());
                    }
                    else if (const auto* binary = llvm::dyn_cast<llvm::BinaryOperator>(&instruction))
                    {
                        const llvm::APInt a = get(binary->getOperand(0)).bits;
                        const llvm::APInt b = get(binary->getOperand(1)).bits;
                        bool overflow = false;
                        switch (binary->getOpcode())
                        {
                        case llvm::Instruction::Add:
                            result.bits = a.sadd_ov(b, overflow);
                            break;
                        case llvm::Instruction::Sub:
                            result.bits = a.ssub_ov(b, overflow);
                            break;
                        case llvm::Instruction::Mul:
                            result.bits = a.smul_ov(b, overflow);
                            break;
                        case llvm::Instruction::And:
                            result.bits = a & b;
                            break;
                        case llvm::Instruction::Or:
                            result.bits = a | b;
                            break;
                        case llvm::Instruction::Xor:
                            result.bits = a ^ b;
                            break;
                        default:
                            throw Stop{"binary"};
                        }
                        if (overflow && llvm::isa<llvm::OverflowingBinaryOperator>(binary) &&
                            binary->hasNoSignedWrap())
                            throw Stop{"undefined overflow"};
                    }
                    else if (const auto* compare = llvm::dyn_cast<llvm::ICmpInst>(&instruction))
                        result.bits = llvm::APInt(1, llvm::ICmpInst::compare(get(compare->getOperand(0)).bits,
                                                                            get(compare->getOperand(1)).bits,
                                                                            compare->getPredicate()));
                    else if (const auto* cast = llvm::dyn_cast<llvm::CastInst>(&instruction))
                    {
                        const llvm::APInt from = get(cast->getOperand(0)).bits;
                        const unsigned width = cast->getType()->getIntegerBitWidth();
                        switch (cast->getOpcode())
                        {
                        case llvm::Instruction::ZExt:
                            result.bits = from.zext(width);
                            break;
                        case llvm::Instruction::SExt:
                            result.bits = from.sext(width);
                            break;
                        case llvm::Instruction::Trunc:
                            result.bits = from.trunc(width);
                            break;
                        default:
                            throw Stop{"cast"};
                        }
                    }
                    else if (const auto* select = llvm::dyn_cast<llvm::SelectInst>(&instruction))
                        result = get(get(select->getCondition()).bits.isZero() ? select->getFalseValue()
                                                                                : select->getTrueValue());
                    else if (const auto* made = llvm::dyn_cast<llvm::CallInst>(&instruction))
                    {
                        const llvm::Function* callee = made->getCalledFunction();
                        if (callee == nullptr)
                            throw Stop{"indirect"};
                        if (callee->isDeclaration())
                        {
                            used += callee->getName() == "use";
                            if (callee->getName() == "input")
                                result.bits = llvm::APInt(32, random_() % 4);
                            else if (!callee->getReturnType()->isVoidTy())
                                result.bits = llvm::APInt(callee->getReturnType()->getIntegerBitWidth(), 0);
                        }
                        else
                        {
                            std::vector<Value> handed;
                            for (const llvm::Use& each : made->args())
                                handed.push_back(get(each));
                            result = run(*callee, handed, made);
                        }
                    }
                    else if (const auto* branch = llvm::dyn_cast<llvm::BranchInst>(&instruction))
                    {
                        next = branch->getSuccessor(0);
                        if (branch->isConditional())
                        {
                            const bool holds = !get(branch->getCondition()).bits.isZero();
                            next = branch->getSuccessor(holds ? 0 : 1);
                            for (const auto& [each, key] : known.keys)
                                if (each == branch)
                                    if (const auto [at, first] = held.emplace(key, holds);
                                        !first && at->second != holds)
                                        fail(function, "key of " + block->getName().str() +
                                                           " holds and does not in one run");
                        }
                        break;
                    }
                    else if (const auto* choice = llvm::dyn_cast<llvm::SwitchInst>(&instruction))
                    {
                        const Value on = get(choice->getCondition());
                        next = choice->getDefaultDest();
                        for (const auto& each : choice->cases())
                            if (each.getCaseValue()->getValue() == on.bits)
                                next = each.getCaseSuccessor();
                        break;
                    }
                    else if (const auto* back = llvm::dyn_cast<llvm::ReturnInst>(&instruction))
                        return back->getReturnValue() != nullptr ? get(back->getReturnValue()) : Value{};
                    else
                        throw Stop{"instruction"};
                    if (instruction.getType()->isIntegerTy())
                        for (const llvm::CallBase* given : {call, static_cast<const llvm::CallBase*>(nullptr)})
                            if (const auto at = known.fixed.find({&instruction, given});
                                at != known.fixed.end() && at->second->getValue() != result.bits)
                                fail(function, "constantInCall gives another value than " +
                                                   instruction.getName().str() + " has");
                    values[&instruction] = result;
                }
                go(block, next);
                previous = block;
                block = next;
            }
        }
    };
} // namespace

int main(int argc, char** argv)
{
    std::ifstream in(argv[1]);
    std::stringstream text;
    text << in.rdbuf();
    const std::string source = text.str();
    llvm::LLVMContext context;
    ctrace::concurrency::CompileError error;
    const auto module = ctrace::concurrency::internal::LLVMIRLoader().parseLL(source, context, error);
    if (module == nullptr)
    {
        std::printf("parse error: %s\n", error.message.c_str());
        return 1;
    }
    const llvm::DataLayout& layout = module->getDataLayout();
    for (const llvm::Function& function : *module)
    {
        if (function.isDeclaration())
            continue;
        Facts& known = facts[&function];
        known.dominators.recalculate(const_cast<llvm::Function&>(function));
        known.cycles.compute(const_cast<llvm::Function&>(function));
        std::vector<const llvm::CallBase*> calls;
        if (function.getName().starts_with("g"))
            for (const llvm::User* user : function.users())
                calls.push_back(llvm::cast<llvm::CallBase>(user));
        std::vector<analysis::InvariantCondition> distinct;
        for (const llvm::BasicBlock& block : function)
        {
            known.runs[&block] = analysis::blockRuns(block, known.cycles, known.dominators, calls);
            if (const auto* branch = llvm::dyn_cast<llvm::BranchInst>(block.getTerminator()))
                if (const auto key = analysis::invariantCondition(*branch, known.dominators, known.cycles))
                {
                    const auto at = llvm::find(distinct, *key);
                    known.keys.emplace_back(branch, at - distinct.begin());
                    if (at == distinct.end())
                        distinct.push_back(*key);
                    ++keyed;
                }
        }
        calls.push_back(nullptr);
        for (const llvm::CallBase* call : calls)
            for (const llvm::Instruction& instruction : llvm::instructions(function))
                if (instruction.getType()->isIntegerTy())
                    if (const auto* constant = llvm::dyn_cast_or_null<llvm::ConstantInt>(
                            constantGiven(instruction, call, known.dominators, layout)))
                    {
                        known.fixed[{&instruction, call}] = constant;
                        ++folded;
                    }
    }
    const std::int64_t interesting[] = {-32769, -129, -128, -127, -3, -2, -1, 0,   1,   2,   3,
                                        4,      5,    127,  128,  129, 254, 255, 256, 257, 258, 259,
                                        260,    511,  512,  513,  65535, 65536, 65537, 65538};
    for (const llvm::Function& function : *module)
    {
        if (function.isDeclaration() || !function.getName().starts_with("f"))
            continue;
        for (unsigned round = 0; round < 60; ++round)
        {
            Machine machine{.slots = {}, .pointers = {}, .globals = {}, .steps = 0, .layout = layout};
            std::vector<Value> arguments;
            for (const llvm::Argument& argument : function.args())
            {
                const std::int64_t chosen =
                    round < 30 && argument.getArgNo() == 0
                        ? interesting[round]
                        : interesting[random_() % std::size(interesting)];
                arguments.push_back(Value{.bits = llvm::APInt(64, static_cast<std::uint64_t>(chosen))
                                                      .trunc(argument.getType()->isIntegerTy()
                                                                 ? argument.getType()->getIntegerBitWidth()
                                                                 : 64)});
            }
            used = 0;
            try
            {
                machine.run(function, arguments, nullptr);
            }
            catch (const Stop& stop)
            {
                if (argc > 2 && std::string(argv[2]) == "-v")
                    std::printf("%s stopped: %s\n", function.getName().str().c_str(), stop.why);
            }
            mostUsed = std::max(mostUsed, used);
        }
    }
    for (const auto& [function, known] : facts)
        for (const auto& [block, runs] : known.runs)
        {
            if (!runs.has_value())
            {
                ++unbounded;
                continue;
            }
            tests += runs->tests.size();
            if (known.cycles.getCycle(block) != nullptr)
            {
                ++bounded;
                tight += mostSeen[block] == runs->runs;
            }
        }
    // The most runs seen of the blocks calling @use, for end-to-end comparisons.
    if (argc > 2 && std::string(argv[2]) == "--max")
        std::printf("TOTAL %u\n", mostUsed);
    if (argc > 2 && std::string(argv[2]) == "--max")
        for (const auto& [function, known] : facts)
            for (const llvm::BasicBlock& block : *function)
                for (const llvm::Instruction& instruction : block)
                    if (const auto* call = llvm::dyn_cast<llvm::CallInst>(&instruction);
                        call != nullptr && call->getCalledFunction() != nullptr &&
                        call->getCalledFunction()->getName() == "use")
                        std::printf("MAX %s %u %s\n", function->getName().str().c_str(), mostSeen[&block],
                                    known.runs.at(&block) ? std::to_string(known.runs.at(&block)->runs).c_str()
                                                          : "none");
    for (const std::string& each : failures)
        std::printf("FAIL %s\n", each.c_str());
    std::printf("runs=%lu cyclic-bounded=%lu tight=%lu unbounded=%lu tests=%lu keys=%lu folded=%lu merged=%lu failures=%zu\n",
                runsMade, bounded, tight, unbounded, tests, keyed, folded, merged, failures.size());
    return failures.empty() ? 0 : 2;
}
