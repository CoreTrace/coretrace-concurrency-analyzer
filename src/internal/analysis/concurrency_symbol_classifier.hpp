// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace llvm
{
    class CallBase;
    class Function;
} // namespace llvm

namespace ctrace::concurrency::internal::analysis
{
    enum class CallKind
    {
        Unknown,
        PThreadCreate,
        PThreadJoin,
        PThreadDetach,
        PThreadMutexLock,
        PThreadMutexUnlock,
        PThreadMutexTryLock,
        PThreadRwLockAcquire,
        PThreadRwLockTryAcquire,
        PThreadRwLockUnlock,
        PThreadSpinLock,
        PThreadSpinUnlock,
        PThreadSpinTryLock,
        PThreadMutexInit,
        PThreadMutexAttrSetType,
        StdThreadCtor,
        StdThreadMove,
        StdThreadJoin,
        StdThreadDetach,
        StdThreadDtor,
        StdJThreadCtor,
        StdMutexLock,
        StdMutexUnlock,
        StdMutexTryLock,
        /// RAII guard constructor (`lock_guard`, `unique_lock`, `scoped_lock`, `shared_lock`).
        StdLockGuardCtor,
        /// RAII guard constructor with a `defer_lock` tag, which does not acquire.
        StdLockGuardDeferredCtor,
        StdLockGuardDtor,
        /// A condition-variable wait that checks nothing on wake-up. The standard permits a
        /// spurious wake-up, so the caller alone decides whether the condition really holds.
        CondWaitWithoutPredicate,
        /// The predicate overload, which rechecks the condition itself and cannot wake early.
        CondWaitWithPredicate,
        /// Duplicates the calling process. The copy inherits the address space but only the
        /// calling thread, which is what makes it delicate in a threaded program.
        ProcessFork,
        /// Replaces the process image, which discards everything the fork inherited.
        ProcessExec,
        /// Collects a terminated child, releasing its entry in the process table.
        ProcessWait,
        /// Enters the initialization of a function-local static (`__cxa_guard_acquire`). It
        /// returns nonzero to the one caller that must initialize, which then holds the guard
        /// until the release; every other caller waits for that release or finds it done.
        StaticInitGuardAcquire,
        /// Ends that initialization, whether it completed (`__cxa_guard_release`) or threw
        /// (`__cxa_guard_abort`), and lets the waiting callers go.
        StaticInitGuardRelease,
        /// Registers the destructor of a thread-local object (`__cxa_thread_atexit`,
        /// `_tlv_atexit`): the runtime calls it, on that object, when the registering thread
        /// ends, in that thread.
        ThreadExitDestructorRegistration,
        /// Runs a routine once for every caller of the same control (`pthread_once`). The runtime
        /// synchronizes the control itself, so the call is not an access to it, whatever type the
        /// C library gives the control: glibc's is a plain `int` no type name identifies.
        PThreadOnce,
    };

    /// Whether operand `index` of a `kind` call holds the attributes a `pthread_create` starts its
    /// thread with. The call only reads them: it neither writes them nor keeps their address, and
    /// it hands the thread nothing of them.
    [[nodiscard]] constexpr bool isThreadAttributes(CallKind kind, unsigned index)
    {
        constexpr unsigned kThreadAttributesOperandIndex = 1;
        return kind == CallKind::PThreadCreate && index == kThreadAttributesOperandIndex;
    }

    /// Whether operand `index` of a `kind` call is a thread handle passed by value: the thread a
    /// `pthread_join` waits for or a `pthread_detach` releases. The value names a thread to the
    /// runtime and designates no memory of the program's, even where the C library makes the
    /// handle a pointer.
    [[nodiscard]] constexpr bool isThreadHandleValue(CallKind kind, unsigned index)
    {
        constexpr unsigned kThreadHandleOperandIndex = 0;
        return (kind == CallKind::PThreadJoin || kind == CallKind::PThreadDetach) &&
               index == kThreadHandleOperandIndex;
    }

    class ConcurrencySymbolClassifier
    {
      public:
        [[nodiscard]] const llvm::Function* directCallee(const llvm::CallBase& call) const;
        [[nodiscard]] CallKind classify(const llvm::CallBase& call) const;
        /// What a call to `callee` is, wherever the call names it from: a call through a pointer
        /// whose target is known is classified as the direct call to that target.
        [[nodiscard]] CallKind classify(const llvm::Function& callee) const;
        /// True when the call targets a lock type that its owner may reacquire. Read from the
        /// callee symbol because a standard library may lower the lock to an unnamed struct,
        /// leaving the type name visible only in the mangled member function.
        [[nodiscard]] bool targetsRecursiveLock(const llvm::CallBase& call) const;
        /// For a guard constructor, true when it is given `std::adopt_lock`: the calling thread
        /// already holds the mutexes it hands over, and the guard only takes charge of releasing
        /// them.
        [[nodiscard]] bool adoptsHeldLocks(const llvm::CallBase& call) const;
        /// True when the callee is declared in namespace `std`: its body is the library's own
        /// implementation of what it does to its arguments.
        [[nodiscard]] bool callsStandardLibrary(const llvm::CallBase& call) const;
        /// True for a call a signal handler may not make. POSIX allows only async-signal-safe
        /// functions there: a handler interrupts its own thread mid-operation, so allocating,
        /// printing or locking can re-enter a structure the interrupted code left inconsistent.
        [[nodiscard]] bool isAsyncSignalUnsafe(const llvm::CallBase& call) const;
        /// True for a call that ends the lifetime of the heap memory its first argument points
        /// to: `free`, or an `operator delete` in any spelling the ABI gives it. Not a `CallKind`:
        /// classifying it would stop the call counting as an access to what it frees.
        [[nodiscard]] bool releasesMemory(const llvm::CallBase& call) const;
        /// True for a call returning the identifier of the thread making it: `pthread_self`. Not
        /// a `CallKind`: the call touches no memory of the program's, and every rule weighing
        /// a call it does not classify would treat it differently.
        [[nodiscard]] bool identifiesCallingThread(const llvm::CallBase& call) const;
        /// True for a call comparing two thread identifiers: `pthread_equal`. Not a `CallKind`, as
        /// `identifiesCallingThread` is not: each identifier names a thread to the runtime and
        /// designates no memory of the program's, even where the C library makes it a pointer, so
        /// the call writes nothing through it and keeps nothing of it, as a join of a handle by
        /// value does not.
        [[nodiscard]] bool comparesThreadIdentifiers(const llvm::CallBase& call) const;
        /// True when operand `operand` is handed to the runtime alone: a thread identifier by
        /// value, or what threads wait on, a lock, a condition, a barrier or a semaphore, whose
        /// bytes the runtime alone changes and whose address no call gives back.
        [[nodiscard]] bool usedByRuntimeOnly(const llvm::CallBase& call, unsigned operand) const;
        /// True when operand `operand` is a condition, a semaphore or the like the call waits on or
        /// wakes, and neither makes nor destroys, which only the program can order: such calls on
        /// one object never conflict with each other, but one does with any other access to it.
        [[nodiscard]] bool waitsOnOrWakes(const llvm::CallBase& call, unsigned operand) const;
        /// True when `function`, which the unit only declares, is a function of the C or POSIX
        /// library listed here, by its name and how many parameters it takes: a program may give
        /// one of its own the name. It keeps no pointer it is handed and writes, of the program's
        /// memory, only where one leads: through none it finds there, as recvmsg does, but the
        /// buffer getline grows.
        [[nodiscard]] static bool isListedLibraryFunction(const llvm::Function& function);
        /// True when the call only reads what operand `operand` leads to: its declaration says so,
        /// it calls a function `isListedLibraryFunction` lists that writes through other operands
        /// at most, as one printing a text does, or the C++ library takes it as a const.
        [[nodiscard]] bool onlyReads(const llvm::CallBase& call, unsigned operand) const;
        /// True when the result of the call is not the pointer handed as `operand`, nor leads where
        /// it does: the call is one of a function `isListedLibraryFunction` lists and gives a copy,
        /// a stream or what the library keeps, or the C++ library prints or reads the operand on
        /// the stream it takes first and gives back.
        [[nodiscard]] bool returnsApart(const llvm::CallBase& call, unsigned operand) const;
        /// True for a function of the C++ library other than those working on thread objects,
        /// whether or not the unit holds its code, as it does of a template's: that code comes from
        /// the library's headers. Handed a part of an object, such a function reads and writes that
        /// part and what the part owns, and gives back or keeps places there only.
        [[nodiscard]] static bool isStandardLibrary(const llvm::Function& function);
        /// True for `name`, a mangled one past the letters telling what it names, when that is a
        /// class or a function of the C++ library.
        [[nodiscard]] static bool inStandardLibrary(std::string_view name);
        /// True when the name of `function`, one of the C++ library, tells of nothing but the
        /// library and the types of the language, so that it works on no class of the program's as
        /// such.
        [[nodiscard]] static bool namesOnlyTheLibrary(const llvm::Function& function);
        /// True when `function`, one of the C++ library, works on characters and numbers, or on the
        /// strings, containers and atomics of the library made of them, which lead to no memory but
        /// their own: it reads no other address there.
        [[nodiscard]] static bool worksOnPlainData(const llvm::Function& function);
        /// The same of what the call hands a function of the C++ library as `operand`: that
        /// function puts no address of the program's there.
        [[nodiscard]] static bool takesPlainData(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library a const as `operand`: the object
        /// of a const member function, or what a pointer or a reference to a const leads to.
        [[nodiscard]] static bool takesConst(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library, as `operand`, what that function
        /// reads and leaves as it is: a const, or a reference to a pointer it copies, or moves, to
        /// make an element of a container, a pair or a tuple, none of which is a class of the
        /// program.
        [[nodiscard]] static bool copiesFrom(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library, as `operand`, a const it only
        /// compares elements with, in a search or a count, and keeps nothing of: pointers, which no
        /// code of the program compares.
        [[nodiscard]] static bool comparesWith(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library, as `operand`, a pointer to
        /// characters or bytes, or a reference to one: what they are part of may be of any type.
        [[nodiscard]] static bool takesBytes(const llvm::CallBase& call, unsigned operand);
        /// True when `function`, one of the C++ library, works on a pointer to a member, which leads
        /// it from an object to any part of it.
        [[nodiscard]] static bool takesMember(const llvm::Function& function);
        /// True when the name of `function` tells of the class `name`, among its types and the
        /// arguments of its templates.
        [[nodiscard]] static bool namesClass(const llvm::Function& function, std::string_view name);
        /// True when the call hands a function of C++, as `operand`, the memory where it makes an
        /// object, its result or the one a constructor is for: what is there before means nothing.
        [[nodiscard]] static bool makesObjectAt(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library, as `operand`, a pointer to a
        /// function, or what a reference leads to and holds one, for it to call.
        [[nodiscard]] static bool takesFunction(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library, as `operand`, a class by value.
        /// Where its name does not tell which operand is one, `ifNotTold` when it takes any.
        [[nodiscard]] static bool takesRecord(const llvm::CallBase& call, unsigned operand,
                                              bool ifNotTold);
        /// True when the call hands a function of the C++ library, as `operand`, an iterator, a
        /// view or references held together: that function may write the places they lead to, which
        /// the call does not show. With `besidePointers`, those that lead to pointers only, as the
        /// iterators of a list of tasks, do not count: no identifier of a thread lies there.
        [[nodiscard]] static bool takesView(const llvm::CallBase& call, unsigned operand,
                                            bool besidePointers = false);
        /// True when `function` is a member of a container of the C++ library: the iterators and the
        /// references it gives lead to memory of the container's own.
        [[nodiscard]] static bool isContainerMember(const llvm::Function& function);
        /// True when what the C++ library makes with `call` leads to the operand `operand` itself, or
        /// to memory it owns, and not where a pointer in it does: a container, an array handed by
        /// reference, or what std::tie or std::ref refers to.
        [[nodiscard]] static bool leadsThere(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library, as `operand`, a list between
        /// braces: that function copies what the list holds, and keeps no address of its own.
        [[nodiscard]] static bool takesBraces(const llvm::CallBase& call, unsigned operand);
        /// True when the call hands a function of the C++ library a pointer as `operand`, itself.
        [[nodiscard]] static bool takesPointer(const llvm::CallBase& call, unsigned operand);
        /// True when what a function of the C++ library makes with `call`, as an iterator, a view
        /// or a smart pointer, may lead where its operand `operand` does: that is no number, nor a
        /// const but for an iterator, a view or a smart pointer.
        [[nodiscard]] static bool leadsOn(const llvm::CallBase& call, unsigned operand);
        /// The size of the characters or numbers that the iterator or the view handed as `operand`
        /// leads to, or that of the largest references held together lead to, pointers included
        /// with `ofPointers`; nothing when it leads to anything else, or when its type does not
        /// tell.
        [[nodiscard]] static std::optional<std::uint64_t>
        bytesViewed(const llvm::CallBase& call, unsigned operand, bool ofPointers);
        /// True when the call does not keep the pointer it is handed as operand `operand`, which
        /// it may give back as its result: one `usedByRuntimeOnly`, any other operand of a call
        /// working on what threads wait on, the memory a call releases, or what an
        /// `isListedLibraryFunction` reads or fills while it runs.
        [[nodiscard]] bool keepsNoPointer(const llvm::CallBase& call, unsigned operand) const;
        /// True when the call hands child termination to the system, which reaps the children
        /// itself. A program that does this leaves no zombie behind and owes no wait.
        [[nodiscard]] bool ignoresChildTermination(const llvm::CallBase& call) const;
        /// The function a `signal` or `sigaction` call installs, when it can be read from the
        /// call site. Null for any other call, or an installation this analysis cannot follow.
        [[nodiscard]] const llvm::Function*
        installedSignalHandler(const llvm::CallBase& call) const;
        [[nodiscard]] static std::string_view toString(CallKind kind);

      private:
        /// What classify() answers depends only on the callee, and a translation unit calls the
        /// same handful of functions over and over. Mutable because the answer is a memo, not a
        /// change of state: a classifier remains logically const.
        ///
        /// Not synchronised, and does not need to be: cross-TU analysis parallelises per unit,
        /// and each unit's facts are built with their own classifier.
        mutable std::unordered_map<const llvm::Function*, CallKind> classificationCache_;
    };
} // namespace ctrace::concurrency::internal::analysis
