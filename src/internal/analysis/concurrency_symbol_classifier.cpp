// SPDX-License-Identifier: Apache-2.0
#include "concurrency_symbol_classifier.hpp"

#include "ir_utils.hpp"
#include "synchronization_effects.hpp"

#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/StringMap.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Value.h>

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ctrace::concurrency::internal::analysis
{
    namespace
    {
        /// Removes Itanium ABI tags (`B<length><chars>`, as in `threadC1B8ne200100Ev`) so that the
        /// structural substrings below match the same way on a tagged and an untagged build.
        /// libc++ tags every function hidden from its ABI, which is most of `<thread>` and
        /// `<mutex>`.
        std::string stripAbiTags(llvm::StringRef name)
        {
            std::string stripped;
            stripped.reserve(name.size());

            for (std::size_t index = 0; index < name.size();)
            {
                if (name[index] != 'B' || index + 1 >= name.size() ||
                    std::isdigit(static_cast<unsigned char>(name[index + 1])) == 0)
                {
                    stripped.push_back(name[index]);
                    ++index;
                    continue;
                }

                std::size_t digitsEnd = index + 1;
                while (digitsEnd < name.size() &&
                       std::isdigit(static_cast<unsigned char>(name[digitsEnd])) != 0)
                {
                    ++digitsEnd;
                }

                const std::size_t tagLength =
                    std::stoul(name.substr(index + 1, digitsEnd - index - 1).str());
                if (digitsEnd + tagLength > name.size())
                {
                    stripped.push_back(name[index]);
                    ++index;
                    continue;
                }

                index = digitsEnd + tagLength;
            }

            return stripped;
        }

        /// The name of `function` without what varies between targets. The names of C++ are long,
        /// and asked about again and again: each is worked out once.
        const std::string& canonicalName(const llvm::Function& function)
        {
            thread_local llvm::StringMap<std::string> known;
            const auto [entry, first] = known.try_emplace(function.getName());
            if (!first)
                return entry->second;
            llvm::StringRef name = function.getName();
            if (name.starts_with("\x01"))
                name = name.drop_front();
            if (name.starts_with("\\01"))
                name = name.drop_front(3);

            // Plain C symbols carry no tags; stripping is a no-op for them.
            return entry->second = name.starts_with("_Z") ? stripAbiTags(name) : name.str();
        }

        /// Itanium-mangled entities declared in namespace `std` start with `_ZNSt`/`_ZNKSt`
        /// (libstdc++) or embed the inline versioning namespace (`_ZNSt3__1`, libc++). Gating the
        /// substring heuristics on this prevents a user type whose name merely contains "thread" or
        /// "mutex" from being mistaken for a standard library primitive.
        bool isStdNamespaceSymbol(llvm::StringRef name)
        {
            return name.starts_with("_ZNSt") || name.starts_with("_ZNKSt") ||
                   name.starts_with("_ZSt") || name.starts_with("_ZNVSt");
        }

        bool isStdThreadCtor(llvm::StringRef name)
        {
            if (!isStdNamespaceSymbol(name) || !name.contains("thread"))
                return false;

            const bool isCtor = name.contains("threadC1") || name.contains("threadC2");
            if (!isCtor)
                return false;

            // Exclude default/copy/move constructors; only thread-starting constructors
            // should materialize lifecycle create facts.
            if (name.contains("threadC1Ev") || name.contains("threadC2Ev") ||
                name.contains("ERKS0_") || name.contains("ERKS_") || name.contains("EOS0_") ||
                name.contains("EOS_"))
            {
                return false;
            }

            return true;
        }

        /// `std::jthread` joins in its destructor, so its construction must not be reported as an
        /// unjoined handle. Its mangling contains "threadC1"/"threadC2" and would otherwise be
        /// classified as a plain `std::thread` constructor.
        bool isStdJThreadCtor(llvm::StringRef name)
        {
            return isStdNamespaceSymbol(name) && name.contains("jthread") &&
                   (name.contains("threadC1") || name.contains("threadC2"));
        }

        bool isStdThreadMove(llvm::StringRef name)
        {
            if (!isStdNamespaceSymbol(name) || !name.contains("thread") ||
                (!name.contains("EOS0_") && !name.contains("EOS_")))
            {
                return false;
            }

            const bool isMoveCtor = name.contains("threadC1") || name.contains("threadC2");
            const bool isMoveAssignment = name.contains("threadaS");
            return isMoveCtor || isMoveAssignment;
        }

        bool isLockGuardTemplate(llvm::StringRef name)
        {
            return name.contains("lock_guard") || name.contains("unique_lock") ||
                   name.contains("scoped_lock") || name.contains("shared_lock");
        }

        bool isStdLockGuardCtor(llvm::StringRef name)
        {
            return isStdNamespaceSymbol(name) && isLockGuardTemplate(name) &&
                   (name.contains("C1E") || name.contains("C2E"));
        }

        /// `unique_lock(m, std::defer_lock)` stores the mutex without locking it.
        bool isDeferredLockGuardCtor(llvm::StringRef name)
        {
            return name.contains("defer_lock");
        }

        bool isStdLockGuardDtor(llvm::StringRef name)
        {
            return isStdNamespaceSymbol(name) && isLockGuardTemplate(name) &&
                   (name.contains("D1Ev") || name.contains("D2Ev"));
        }

        bool matchesPlainSymbol(llvm::StringRef actual, llvm::StringRef expected)
        {
            return actual == expected ||
                   (actual.starts_with("_") && actual.drop_front() == expected);
        }

        bool isStdMutexLock(llvm::StringRef name)
        {
            if (!isStdNamespaceSymbol(name) || !name.contains("mutex"))
                return false;

            return name.contains("4lockEv") || name.contains("11lock_sharedEv");
        }

        bool isStdMutexUnlock(llvm::StringRef name)
        {
            if (!isStdNamespaceSymbol(name) || !name.contains("mutex"))
                return false;

            return name.contains("6unlockEv") || name.contains("13unlock_sharedEv");
        }

        bool isStdMutexTryLock(llvm::StringRef name)
        {
            if (!isStdNamespaceSymbol(name) || !name.contains("mutex"))
                return false;

            return name.contains("8try_lockEv") || name.contains("15try_lock_sharedEv");
        }

        /// Whether a condition-variable wait rechecks the condition itself, or leaves that to
        /// its caller. Nothing but the callee's own signature can answer it.
        ///
        /// Counting arguments does not work: the usual predicate is a captureless lambda, an
        /// empty class that clang drops from the lowered signature, so both overloads arrive
        /// with the same arity. The mangled name keeps what the lowering discards.
        std::optional<bool> conditionWaitRechecksItself(llvm::StringRef name)
        {
            if (!isStdNamespaceSymbol(name) || !name.contains("condition_variable"))
                return std::nullopt;

            // `wait` comes in two shapes: the bare one is an ordinary member, the predicate one
            // is a template, and the mangling marks the difference with `I` against `E`.
            if (name.contains("4waitE"))
                return false;
            if (name.contains("4waitI"))
                return true;

            // `wait_for` and `wait_until` are both templates, so template arguments separate
            // nothing. Their return type does: the bare form yields `cv_status`, the predicate
            // form yields `bool`.
            if (name.contains("wait_for") || name.contains("wait_until"))
                return !name.contains("9cv_status");

            return std::nullopt;
        }

        bool isStdThreadJoin(llvm::StringRef name)
        {
            return isStdNamespaceSymbol(name) && name.contains("thread") &&
                   name.contains("4joinEv");
        }

        /// `~thread()` neither joins nor detaches; it terminates when the handle is still
        /// joinable. It is recognized only so that it is not mistaken for an ownership transfer.
        bool isStdThreadDtor(llvm::StringRef name)
        {
            return isStdNamespaceSymbol(name) && name.contains("thread") &&
                   (name.contains("threadD1") || name.contains("threadD2"));
        }

        bool isStdThreadDetach(llvm::StringRef name)
        {
            return isStdNamespaceSymbol(name) && name.contains("thread") &&
                   name.contains("6detachEv");
        }
    } // namespace

    const llvm::Function*
    ConcurrencySymbolClassifier::directCallee(const llvm::CallBase& call) const
    {
        const llvm::Value* calledOperand = call.getCalledOperand();
        if (calledOperand == nullptr)
            return nullptr;

        calledOperand = calledOperand->stripPointerCasts();
        return llvm::dyn_cast<llvm::Function>(calledOperand);
    }

    bool ConcurrencySymbolClassifier::targetsRecursiveLock(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr)
            return false;

        const std::string& canonical = canonicalName(*callee);
        return llvm::StringRef(canonical).contains("recursive_mutex") ||
               llvm::StringRef(canonical).contains("recursive_timed_mutex");
    }

    bool ConcurrencySymbolClassifier::adoptsHeldLocks(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr)
            return false;

        // `adopt_lock_t` is an empty tag the lowering drops from the arguments; only the
        // constructor's mangled signature still names it.
        return llvm::StringRef(canonicalName(*callee)).contains("adopt_lock");
    }

    bool ConcurrencySymbolClassifier::callsStandardLibrary(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        return callee != nullptr && isStdNamespaceSymbol(canonicalName(*callee));
    }

    namespace
    {
        /// The function a value denotes, once casts are stripped. Kept local so the classifier
        /// stays free of the IR-walking layer that depends on it.
        const llvm::Function* functionBehind(const llvm::Value& value)
        {
            return llvm::dyn_cast<llvm::Function>(value.stripPointerCastsAndAliases());
        }
    } // namespace

    bool ConcurrencySymbolClassifier::releasesMemory(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr || call.arg_size() == 0)
            return false;

        const std::string& canonical = canonicalName(*callee);
        const llvm::StringRef name = canonical;
        return matchesPlainSymbol(name, "free") || name.starts_with("_ZdlPv") ||
               name.starts_with("_ZdaPv");
    }

    bool ConcurrencySymbolClassifier::identifiesCallingThread(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        return callee != nullptr && matchesPlainSymbol(canonicalName(*callee), "pthread_self");
    }

    bool ConcurrencySymbolClassifier::comparesThreadIdentifiers(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        return callee != nullptr && matchesPlainSymbol(canonicalName(*callee), "pthread_equal");
    }

    namespace
    {
        /// What is known of a function of the C or POSIX library: how many parameters it takes and,
        /// a bit each, the operands leading to memory of the program's it writes, by position, and
        /// what follows. A stream is the library's own.
        struct LibraryFunction
        {
            unsigned parameters;
            unsigned effects;
        };

        /// It writes through the operands past its parameters.
        constexpr unsigned kVariadic = 1U << 31;
        /// It leaves, where it writes, a pointer into what it reads.
        constexpr unsigned kKept = 1U << 30;
        /// Its result leads nowhere an operand does.
        constexpr unsigned kApart = 1U << 29;

        template <typename... Position> constexpr unsigned at(Position... operand)
        {
            return ((1U << operand) | ...);
        }

        /// What is known of `function`, null for a call naming none, when it is a listed one the
        /// unit only declares.
        const LibraryFunction* libraryFunctionListedAs(const llvm::Function* function)
        {
            if (function == nullptr || !function->isDeclaration())
                return nullptr;
            // ponytail: those threads call most; one missing here is taken for another unit's when
            // LLVM does not know it either, to keep what it is handed and to write through it.
            static const std::unordered_map<std::string_view, LibraryFunction> kFunctions{
                {"__assert_fail", {4, 0}},
                {"__assert_rtn", {4, 0}},
                {"__errno_location", {0, kApart}},
                {"__error", {0, kApart}},
                {"__fprintf_chk", {3, 0}},
                {"__isoc23_sscanf", {2, kVariadic}},
                {"__isoc99_sscanf", {2, kVariadic}},
                {"__memcpy_chk", {4, at(0)}},
                {"__memmove_chk", {4, at(0)}},
                {"__memset_chk", {4, at(0)}},
                {"__printf_chk", {2, 0}},
                {"__snprintf_chk", {5, at(0)}},
                {"__sprintf_chk", {4, at(0)}},
                {"__strcat_chk", {3, at(0)}},
                {"__strcpy_chk", {3, at(0)}},
                {"__strncpy_chk", {4, at(0)}},
                {"__vsnprintf_chk", {6, at(0, 5)}},
                {"_exit", {1, 0}},
                {"accept", {3, at(1, 2)}},
                {"access", {2, 0}},
                {"arc4random", {0, 0}},
                {"atof", {1, 0}},
                {"atoi", {1, 0}},
                {"atol", {1, 0}},
                {"atoll", {1, 0}},
                {"bind", {3, 0}},
                {"clock", {0, 0}},
                {"clock_gettime", {2, at(1)}},
                {"clock_nanosleep", {4, at(3)}},
                {"close", {1, 0}},
                {"closedir", {1, 0}},
                {"connect", {3, 0}},
                {"epoll_ctl", {4, 0}},
                {"epoll_wait", {4, at(1)}},
                {"fclose", {1, 0}},
                {"fcntl", {2, kVariadic}},
                {"feof", {1, 0}},
                {"ferror", {1, 0}},
                {"fflush", {1, 0}},
                {"fgetc", {1, 0}},
                {"fgets", {3, at(0)}},
                {"fileno", {1, 0}},
                {"fopen", {2, kApart}},
                {"fprintf", {2, 0}},
                {"fputc", {2, 0}},
                {"fputs", {2, 0}},
                {"fread", {4, at(0)}},
                {"freeaddrinfo", {1, at(0)}},
                {"fseek", {3, 0}},
                {"fstat", {2, at(1)}},
                {"fsync", {1, 0}},
                {"ftell", {1, 0}},
                {"fwrite", {4, 0}},
                {"getaddrinfo", {4, at(3)}},
                {"getc", {1, 0}},
                {"getcwd", {2, at(0)}},
                {"getenv", {1, kApart}},
                {"gethostname", {2, at(0)}},
                {"getline", {3, at(0, 1)}},
                {"getpid", {0, 0}},
                {"getrandom", {3, at(0)}},
                {"gettid", {0, 0}},
                {"gettimeofday", {2, at(0, 1)}},
                {"gmtime", {1, kApart}},
                {"gmtime_r", {2, at(1)}},
                {"inet_ntop", {4, at(2)}},
                {"inet_pton", {3, at(2)}},
                {"kevent", {6, at(3)}},
                {"listen", {2, 0}},
                {"localtime", {1, kApart}},
                {"localtime_r", {2, at(1)}},
                {"lseek", {3, 0}},
                {"lstat", {2, at(1)}},
                {"memchr", {3, 0}},
                {"memcmp", {3, 0}},
                {"memcpy", {3, at(0)}},
                {"memmove", {3, at(0)}},
                {"memset", {3, at(0)}},
                {"mkdir", {2, 0}},
                {"mktime", {1, at(0)}},
                {"mmap", {6, at(0)}},
                {"munmap", {2, at(0)}},
                {"nanosleep", {2, at(1)}},
                {"open", {2, 0}},
                {"opendir", {1, kApart}},
                {"perror", {1, 0}},
                {"pipe", {1, at(0)}},
                {"poll", {3, at(0)}},
                {"pread", {4, at(1)}},
                {"printf", {1, 0}},
                {"pthread_getname_np", {3, at(1)}},
                {"pthread_setname_np", {2, 0}},
                {"putc", {2, 0}},
                {"putchar", {1, 0}},
                {"puts", {1, 0}},
                {"pwrite", {4, 0}},
                {"rand", {0, 0}},
                {"rand_r", {1, at(0)}},
                {"random", {0, 0}},
                {"read", {3, at(1)}},
                {"readdir", {1, kApart}},
                {"readlink", {3, at(1)}},
                {"recv", {4, at(1)}},
                {"recvfrom", {6, at(1, 4, 5)}},
                {"remove", {1, 0}},
                {"rename", {2, 0}},
                {"rewind", {1, 0}},
                {"rmdir", {1, 0}},
                {"sched_get_priority_max", {1, 0}},
                {"sched_get_priority_min", {1, 0}},
                {"sched_getaffinity", {3, at(2)}},
                {"sched_getcpu", {0, 0}},
                {"sched_getparam", {2, at(1)}},
                {"sched_getscheduler", {1, 0}},
                {"sched_rr_get_interval", {2, at(1)}},
                {"sched_setaffinity", {3, 0}},
                {"sched_setparam", {2, 0}},
                {"sched_setscheduler", {3, 0}},
                {"sched_yield", {0, 0}},
                {"select", {5, at(1, 2, 3, 4)}},
                {"sem_clockwait", {3, at(0)}},
                {"sem_close", {1, at(0)}},
                {"sem_destroy", {1, at(0)}},
                {"sem_getvalue", {2, at(0, 1)}},
                {"sem_init", {3, at(0)}},
                {"sem_open", {2, kApart}},
                {"sem_post", {1, at(0)}},
                {"sem_timedwait", {2, at(0)}},
                {"sem_trywait", {1, at(0)}},
                {"sem_unlink", {1, 0}},
                {"sem_wait", {1, at(0)}},
                {"send", {4, 0}},
                {"sendto", {6, 0}},
                {"setsockopt", {5, 0}},
                {"shutdown", {2, 0}},
                {"sleep", {1, 0}},
                {"snprintf", {3, at(0)}},
                {"socket", {3, 0}},
                {"sprintf", {2, at(0)}},
                {"srand", {1, 0}},
                {"srandom", {1, 0}},
                {"sscanf", {2, kVariadic}},
                {"stat", {2, at(1)}},
                {"stpcpy", {2, at(0)}},
                {"strcasecmp", {2, 0}},
                {"strcat", {2, at(0)}},
                {"strchr", {2, 0}},
                {"strcmp", {2, 0}},
                {"strcpy", {2, at(0)}},
                {"strcspn", {2, 0}},
                {"strdup", {1, kApart}},
                {"strerror", {1, kApart}},
                {"strerror_r", {3, at(1)}},
                {"strftime", {4, at(0)}},
                {"strlen", {1, 0}},
                {"strncasecmp", {3, 0}},
                {"strncat", {3, at(0)}},
                {"strncmp", {3, 0}},
                {"strncpy", {3, at(0)}},
                {"strndup", {2, kApart}},
                {"strnlen", {2, 0}},
                {"strpbrk", {2, 0}},
                {"strrchr", {2, 0}},
                {"strspn", {2, 0}},
                {"strstr", {2, 0}},
                {"strtod", {2, at(1) | kKept}},
                {"strtof", {2, at(1) | kKept}},
                {"strtol", {3, at(1) | kKept}},
                {"strtoll", {3, at(1) | kKept}},
                {"strtoul", {3, at(1) | kKept}},
                {"strtoull", {3, at(1) | kKept}},
                {"sysconf", {1, 0}},
                {"syslog", {2, 0}},
                {"system", {1, 0}},
                {"time", {1, at(0)}},
                {"tolower", {1, 0}},
                {"toupper", {1, 0}},
                {"unlink", {1, 0}},
                {"usleep", {1, 0}},
                {"vfprintf", {3, at(2)}},
                {"vprintf", {2, at(1)}},
                {"vsnprintf", {4, at(0, 3)}},
                {"vsprintf", {3, at(0, 2)}},
                {"write", {3, 0}}};
            const std::string& canonical = canonicalName(*function);
            std::string_view name = canonical;
            auto listed = kFunctions.find(name);
            if (listed == kFunctions.end() && name.starts_with('_'))
                listed = kFunctions.find(name.substr(1));
            return listed != kFunctions.end() && listed->second.parameters == function->arg_size()
                       ? &listed->second
                       : nullptr;
        }

        /// Whether printing by `format` may store how much was printed (%n): unless it is a known
        /// text without that conversion.
        bool mayStoreCount(const llvm::Value& format)
        {
            llvm::StringRef text;
            if (!format.getType()->isPointerTy() || !llvm::getConstantStringInfo(&format, text))
                return true;
            for (std::size_t at = text.find('%'); at != llvm::StringRef::npos;
                 at = text.find('%', at + 1))
            {
                at = text.find_first_not_of("-+ #0123456789.*$'IhlqjztLw", at + 1);
                if (at == llvm::StringRef::npos)
                    return false;
                if (text[at] == 'n')
                    return true;
            }
            return false;
        }
    } // namespace

    bool ConcurrencySymbolClassifier::isListedLibraryFunction(const llvm::Function& function)
    {
        const LibraryFunction* listed = libraryFunctionListedAs(&function);
        return listed != nullptr && (listed->effects & kKept) == 0;
    }

    bool ConcurrencySymbolClassifier::returnsApart(const llvm::CallBase& call,
                                                   unsigned operand) const
    {
        const llvm::Function* callee = directCallee(call);
        if (operand != 0 && callee != nullptr && isStandardLibrary(*callee))
        {
            const std::optional<DemangledName> name = demangleFunction(callee->getName());
            return name.has_value() && (name->base == "operator<<" || name->base == "operator>>");
        }
        const LibraryFunction* listed = libraryFunctionListedAs(callee);
        return listed != nullptr && (listed->effects & kApart) != 0;
    }

    namespace
    {
        /// Whether `accepts` every word of `text`, a name of C++ or a type, but the numbers: each
        /// with the letter before it.
        template <typename Accepts> bool everyWord(std::string_view text, const Accepts& accepts)
        {
            const auto inWord = [](char letter)
            { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_'; };
            for (std::size_t at = 0; at < text.size(); ++at)
            {
                if (!inWord(text[at]))
                    continue;
                const std::size_t start = at;
                while (at < text.size() && inWord(text[at]))
                    ++at;
                if (std::isdigit(static_cast<unsigned char>(text[start])) == 0 &&
                    !accepts(text.substr(start, at - start), start == 0 ? ' ' : text[start - 1]))
                    return false;
            }
            return true;
        }

        /// The types of the language, but the pointers, as names of C++ spell them.
        bool isPlainWord(std::string_view word)
        {
            static const std::unordered_set<std::string_view> kPlain{
                "bool",     "char",     "short",  "int",      "long",    "float",
                "double",   "unsigned", "signed", "__int128", "wchar_t", "char8_t",
                "char16_t", "char32_t", "const",  "volatile"};
            return kPlain.contains(word);
        }

        /// The name of `function`, one of C++; nothing when it tells none.
        const std::optional<DemangledName>& nameOf(const llvm::Function& function)
        {
            thread_local llvm::StringMap<std::optional<DemangledName>> known;
            const auto [name, first] = known.try_emplace(function.getName());
            if (first)
                name->second = demangleFunction(function.getName());
            return name->second;
        }

        /// The whole name of `function` as C++ writes it, with its types and its arguments.
        const std::string& writtenName(const llvm::Function& function)
        {
            thread_local llvm::StringMap<std::string> known;
            const auto [name, first] = known.try_emplace(function.getName());
            if (first)
                name->second = llvm::demangle(function.getName().str());
            return name->second;
        }

        /// Whether `name` tells of a member of a class: of a template, or a constructor, a
        /// destructor or an operator, and not only of a function in a namespace.
        bool namesMember(const DemangledName& name)
        {
            return name.constructor || name.context.ends_with('>') || name.base.starts_with('~') ||
                   name.base.starts_with("operator");
        }

        /// Whether a parameter of `type` is handed as a record, in no register when it is empty or
        /// in several.
        bool isHandedByParts(std::string_view type)
        {
            return !type.ends_with('*') && !type.ends_with('&') &&
                   type.find("(*") == std::string_view::npos &&
                   type.find("(&") == std::string_view::npos &&
                   !everyWord(type, [](std::string_view word, char) { return isPlainWord(word); });
        }

        /// Whether `type` is that of an iterator or a view, which leads to places of another
        /// object.
        bool leadsElsewhere(llvm::StringRef type)
        {
            static constexpr llvm::StringRef kViews[] = {
                "iterator<", "_iter<", "span<", "atomic_ref<", "subrange<", "_view<", "mdspan<"};
            return llvm::any_of(kViews,
                                [&type](llvm::StringRef view) { return type.contains(view); });
        }

        /// Whether `type` is that of a view made of a pointer and a size, which may take a register
        /// for each.
        bool isPointerAndSize(llvm::StringRef type)
        {
            const llvm::StringRef name = type.split('<').first;
            return type.contains("<") &&
                   (name.ends_with("initializer_list") || name.ends_with("basic_string_view") ||
                    // One of a size the type tells keeps the pointer alone.
                    (name.ends_with("span") && type.contains(", 18446744073709551615")));
        }

        /// The type `callee`, a function of C++, takes what `call` hands it as `operand` with:
        /// empty for the object of a member function, and nothing when its name does not tell, as
        /// where a record of the program takes several registers. A class with nothing in it takes
        /// none.
        std::optional<std::string_view> typeHanded(const llvm::CallBase& call,
                                                   const llvm::Function& callee, unsigned operand)
        {
            const std::optional<DemangledName>& name = nameOf(callee);
            // Where the result goes in memory comes first, then the object of a member function.
            const std::size_t result = call.hasStructRetAttr() ? 1 : 0;
            if (!name.has_value() || operand < result)
                return std::nullopt;
            const std::size_t handed = call.arg_size() - result;
            const std::size_t typed = name->parameters.size();
            const std::size_t object = llvm::any_of(name->parameters, isHandedByParts)
                                           ? (namesMember(*name) ? 1 : 0)
                                           : handed - std::min(handed, typed);
            const bool missing = handed < typed + object;
            const bool more = handed > typed + object;
            std::optional<std::string_view> found;
            std::size_t at = object;
            if (object == 1 && operand == result)
                found = std::string_view{};
            for (const std::string& type : name->parameters)
            {
                if (missing && isHandedByParts(type) && !leadsElsewhere(type))
                    continue;
                const std::size_t taken = more && isPointerAndSize(type) ? 2 : 1;
                if (operand - result >= at && operand - result < at + taken)
                    found = type;
                at += taken;
            }
            return object <= 1 && at == handed ? found : std::nullopt;
        }
    } // namespace

    bool ConcurrencySymbolClassifier::takesConst(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const unsigned result = call.hasStructRetAttr() ? 1U : 0U;
        const std::string& canonical = canonicalName(*callee);
        const llvm::StringRef name = canonical;
        if (operand == result && name.starts_with("_ZN"))
            return name.starts_with("_ZNK");
        const std::optional<std::string_view> type = typeHanded(call, *callee, operand);
        return type.has_value() && (type->ends_with(" const*") || type->ends_with(" const&"));
    }

    bool ConcurrencySymbolClassifier::takesRecord(const llvm::CallBase& call, unsigned operand,
                                                  bool ifNotTold)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee) || !nameOf(*callee).has_value())
            return false;
        const std::optional<std::string_view> type = typeHanded(call, *callee, operand);
        return type.has_value()
                   ? !type->empty() && isHandedByParts(*type)
                   : ifNotTold && llvm::any_of(nameOf(*callee)->parameters, isHandedByParts);
    }

    bool ConcurrencySymbolClassifier::takesBytes(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const std::optional<std::string_view> told = typeHanded(call, *callee, operand);
        llvm::StringRef type = told.value_or("");
        for (const llvm::StringRef ending : {"&", "&", " const", "*", " const"})
            type.consume_back(ending);
        return !type.empty() && (type.ends_with("char") || type == "std::byte") &&
               told->find('*') != std::string_view::npos;
    }

    bool ConcurrencySymbolClassifier::takesMember(const llvm::Function& function)
    {
        return writtenName(function).find("::*") != std::string::npos;
    }

    bool ConcurrencySymbolClassifier::namesClass(const llvm::Function& function,
                                                 std::string_view name)
    {
        const std::string_view written = writtenName(function);
        const auto inWord = [](char letter)
        { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_'; };
        for (std::size_t at = written.find(name); at != std::string_view::npos;
             at = written.find(name, at + 1))
            if ((at == 0 || !inWord(written[at - 1])) &&
                (at + name.size() == written.size() || !inWord(written[at + name.size()])))
                return true;
        return false;
    }

    bool ConcurrencySymbolClassifier::makesObjectAt(const llvm::CallBase& call, unsigned operand)
    {
        if (operand != 0 || call.hasStructRetAttr())
            return operand == 0;
        const llvm::Function* callee = call.getCalledFunction();
        return callee != nullptr && nameOf(*callee).has_value() && nameOf(*callee)->constructor;
    }

    bool ConcurrencySymbolClassifier::takesFunction(const llvm::CallBase& call, unsigned operand)
    {
        // The one of its functions without a name of C++, ending the program, takes an exception.
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee) || !callee->getName().contains("_Z") ||
            makesObjectAt(call, operand))
            return false;
        // A pointer to one, or a reference.
        const auto leadsToOne = [](llvm::StringRef type)
        { return type.contains("(*") || type.contains("(&)(") || type.contains("(&&)("); };
        if (const std::optional<std::string_view> type = typeHanded(call, *callee, operand))
            return leadsToOne(*type);
        const std::optional<DemangledName>& name = nameOf(*callee);
        return !name.has_value() || llvm::any_of(name->parameters, leadsToOne);
    }

    namespace
    {
        /// Whether what `type`, an iterator or a view, leads to is pointers only, and none of the
        /// opaque record a pthread_t points to on Darwin: each name in it, but those of templates
        /// of the library, is that of a pointee, and an iterator wrapping a pointer wraps one to a
        /// pointer.
        bool leadsToPointers(llvm::StringRef type)
        {
            for (const llvm::StringRef wrapper :
                 {"__normal_iterator<", "__wrap_iter<", "__bounded_iter<"})
                for (llvm::StringRef rest = type.split(wrapper).second; !rest.empty();
                     rest = rest.split(wrapper).second)
                {
                    const llvm::StringRef wrapped =
                        rest.take_until([](char letter) { return letter == ',' || letter == '>'; });
                    if (!wrapped.ends_with("**") && !wrapped.ends_with("* const*"))
                        return false;
                }
            bool found = false;
            while (!type.empty())
            {
                const llvm::StringRef name = type.take_while(
                    [](char letter)
                    {
                        return std::isalnum(static_cast<unsigned char>(letter)) != 0 ||
                               letter == '_' || letter == ':';
                    });
                type = type.drop_front(std::max<std::size_t>(name.size(), 1));
                const bool ofLibrary = name.starts_with("std::") || name.starts_with("__gnu_cxx::");
                if (name.empty() || name == "const" || (ofLibrary && type.starts_with("<")) ||
                    std::isdigit(static_cast<unsigned char>(name.front())) != 0)
                    continue;
                type.consume_front(" const");
                if (name == "_opaque_pthread_t" || !type.starts_with("*"))
                    return false;
                found = true;
            }
            return found;
        }
    } // namespace

    bool ConcurrencySymbolClassifier::takesView(const llvm::CallBase& call, unsigned operand,
                                                bool besidePointers)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const std::optional<DemangledName>& name = nameOf(*callee);
        if (!name.has_value())
            return true;
        // A pair or a tuple of references.
        const auto holdsReferences = [](llvm::StringRef type)
        {
            return (type.contains("pair<") || type.contains("tuple<")) &&
                   (type.contains("&,") || type.contains("&>"));
        };
        const auto counts = [besidePointers](llvm::StringRef type)
        { return !besidePointers || !leadsToPointers(type); };
        const auto isView = [&](llvm::StringRef type)
        { return (holdsReferences(type) || leadsElsewhere(type)) && counts(type); };
        const std::optional<std::string_view> type = typeHanded(call, *callee, operand);
        const llvm::StringRef context = name->context;
        // The members of a view give the place they lead to, but those that write it themselves.
        if (type.has_value() && type->empty())
            return (holdsReferences(context) || context.contains("insert_iterator<") ||
                    context.contains("atomic_ref<")) &&
                   counts(context);
        // Those of a container work on its own elements, and operators compare or step.
        if (name->base != "operator()" &&
            (context.ends_with(">") || name->base.starts_with("operator")))
            return false;
        return type.has_value() ? isView(*type) : llvm::any_of(name->parameters, isView);
    }

    namespace
    {
        /// Whether `type`, or what a reference of that type leads to, is a container of the C++
        /// library.
        bool isContainer(llvm::StringRef type)
        {
            static const std::unordered_set<std::string_view> kContainers{"vector",
                                                                          "deque",
                                                                          "list",
                                                                          "forward_list",
                                                                          "map",
                                                                          "multimap",
                                                                          "set",
                                                                          "multiset",
                                                                          "unordered_map",
                                                                          "unordered_set",
                                                                          "unordered_multimap",
                                                                          "unordered_multiset",
                                                                          "array",
                                                                          "basic_string",
                                                                          "stack",
                                                                          "queue",
                                                                          "priority_queue"};
            for (const llvm::StringRef ending : {"&", "&", " const"})
                type.consume_back(ending);
            return type.ends_with(">") &&
                   kContainers.contains(std::string_view(type.split('<').first.rsplit(':').second));
        }
    } // namespace

    bool ConcurrencySymbolClassifier::isContainerMember(const llvm::Function& function)
    {
        return isStandardLibrary(function) && nameOf(function).has_value() &&
               isContainer(nameOf(function)->context);
    }

    bool ConcurrencySymbolClassifier::leadsThere(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const std::optional<std::string_view> type = typeHanded(call, *callee, operand);
        if (!type.has_value())
            return false;
        const std::string& base = nameOf(*callee)->base;
        return isContainer(type->empty() ? nameOf(*callee)->context : *type) ||
               type->ends_with(']') || base == "tie" || base == "ref";
    }

    bool ConcurrencySymbolClassifier::takesBraces(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        return callee != nullptr && isStandardLibrary(*callee) &&
               llvm::StringRef(typeHanded(call, *callee, operand).value_or(""))
                   .contains("initializer_list<");
    }

    bool ConcurrencySymbolClassifier::takesPointer(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        return callee != nullptr && isStandardLibrary(*callee) &&
               typeHanded(call, *callee, operand).value_or("").ends_with('*');
    }

    std::optional<std::uint64_t>
    ConcurrencySymbolClassifier::bytesViewed(const llvm::CallBase& call, unsigned operand,
                                             bool ofPointers)
    {
        static const std::unordered_map<std::string_view, std::uint64_t> kSizes{
            {"bool", 1},  {"char", 1},           {"signed char", 1},   {"unsigned char", 1},
            {"short", 2}, {"unsigned short", 2}, {"int", 4},           {"unsigned int", 4},
            {"float", 4}, {"long", 8},           {"unsigned long", 8}, {"double", 8}};
        const llvm::Function* callee = call.getCalledFunction();
        const std::optional<std::string_view> told =
            callee != nullptr ? typeHanded(call, *callee, operand) : std::nullopt;
        llvm::StringRef type = told.value_or("");
        // Of references held together, the largest.
        if (told.has_value() && type.empty())
        {
            llvm::SmallVector<llvm::StringRef, 4> held;
            llvm::StringRef(nameOf(*callee)->context)
                .split('<')
                .second.drop_back()
                .split(held, ", ");
            std::uint64_t largest = 0;
            for (llvm::StringRef each : held)
            {
                const bool reference = each.consume_back("&");
                const auto size = kSizes.find(std::string_view(each));
                if (!reference || (size == kSizes.end() && !(ofPointers && each.ends_with("*"))))
                    return std::nullopt;
                largest =
                    std::max(largest, size != kSizes.end() ? size->second
                                                           : call.getDataLayout().getPointerSize());
            }
            return largest;
        }
        // An iterator may be made of another, or wrap a pointer; an inserter changes a container.
        while (type.contains("<"))
        {
            const auto [view, made] = type.split('<');
            if ((!view.ends_with("iterator") && !view.ends_with("_iter") &&
                 !view.ends_with("span")) ||
                view.ends_with("insert_iterator"))
                return std::nullopt;
            type = made.take_until([](char letter) { return letter == ','; });
        }
        type = type.take_until([](char letter) { return letter == '*' || letter == '>'; });
        const auto size = kSizes.find(std::string_view(type));
        return size != kSizes.end() ? std::optional(size->second) : std::nullopt;
    }

    bool ConcurrencySymbolClassifier::onlyReads(const llvm::CallBase& call, unsigned operand) const
    {
        if (call.onlyReadsMemory(operand))
            return true;
        const llvm::Function* callee = directCallee(call);
        if (callee != nullptr && isStandardLibrary(*callee))
        {
            // std::get gives a reference to an element, as a binding to those of a pair does.
            const std::optional<DemangledName>& name = nameOf(*callee);
            return takesConst(call, operand) ||
                   (name.has_value() && name->base == "get" && !name->context.ends_with('>'));
        }
        const LibraryFunction* listed = libraryFunctionListedAs(callee);
        if (listed == nullptr)
            return false;
        if (operand < listed->parameters)
            return (listed->effects & at(operand)) == 0;
        // The format a call prints by is its last parameter.
        return (listed->effects & kVariadic) == 0 &&
               !mayStoreCount(*call.getArgOperand(listed->parameters - 1));
    }

    namespace
    {
        /// Whether `function`, which the unit only declares, is one of the runtime's or of the C++
        /// library's that work on what threads wait on, a mutex, a condition, a read-write lock, a
        /// spin lock, a barrier or a semaphore, which it takes first.
        bool worksOnWaitedObject(const llvm::Function& function)
        {
            static constexpr std::string_view kPrefixes[] = {"pthread_mutex_", "pthread_cond_",
                                                             "pthread_rwlock_", "pthread_spin_",
                                                             "pthread_barrier_"};
            const std::string& canonical = canonicalName(function);
            llvm::StringRef name = canonical;
            if (isStdNamespaceSymbol(name))
                return name.contains("mutex") || name.contains("condition_variable");
            name.consume_front("_");
            // A program may start the names of its own functions as those on semaphores do.
            return std::any_of(std::begin(kPrefixes), std::end(kPrefixes),
                               [&name](std::string_view prefix)
                               { return name.starts_with(prefix); }) ||
                   (name.starts_with("sem_") && name != "sem_open" && name != "sem_unlink" &&
                    ConcurrencySymbolClassifier::isListedLibraryFunction(function));
        }
    } // namespace

    bool ConcurrencySymbolClassifier::usedByRuntimeOnly(const llvm::CallBase& call,
                                                        unsigned operand) const
    {
        const CallKind kind = classify(call);
        if (isThreadHandleValue(kind, operand) ||
            (plainLockEffect(kind).has_value() && operand == kLockOperandIndex))
            return true;
        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr || !callee->isDeclaration() || !worksOnWaitedObject(*callee))
            return false;
        // A wait on a condition takes its lock next, or what holds it. What else a call is handed
        // is the program's: attributes, a deadline, a place to fill.
        const llvm::StringRef name = callee->getName();
        return operand == 0 || (operand == 1 && name.contains("cond") && name.contains("wait"));
    }

    bool ConcurrencySymbolClassifier::waitsOnOrWakes(const llvm::CallBase& call,
                                                     unsigned operand) const
    {
        static constexpr std::string_view kMakingOrDestroying[] = {"_init", "_destroy", "C1Ev",
                                                                   "C2Ev",  "D1Ev",     "D2Ev"};
        const llvm::Function* callee = directCallee(call);
        return callee != nullptr && classify(call) == CallKind::Unknown &&
               usedByRuntimeOnly(call, operand) &&
               llvm::none_of(kMakingOrDestroying, [&](std::string_view ending)
                             { return callee->getName().ends_with(ending); });
    }

    bool ConcurrencySymbolClassifier::inStandardLibrary(std::string_view mangled)
    {
        llvm::StringRef name = mangled;
        // How a member function takes its object comes first.
        if (name.consume_front("N"))
            name = name.drop_while([](char letter)
                                   { return llvm::StringRef("rVKRO").contains(letter); });
        // Its names are shortened: St for its namespace, the others for some of its classes.
        return name.starts_with("9__gnu_cxx") ||
               (name.size() > 1 && name[0] == 'S' && llvm::StringRef("tabsiod").contains(name[1]));
    }

    bool ConcurrencySymbolClassifier::isStandardLibrary(const llvm::Function& function)
    {
        const std::string& canonical = canonicalName(function);
        llvm::StringRef name = canonical;
        // The compiler calls the library's terminate through a function of its own.
        if (name == "__clang_call_terminate")
            return true;
        // The threads it starts, moves and joins are followed instead. What a function of its own
        // declares inside bears the name of that function.
        if (!name.consume_front("_Z") || name.contains("6thread") || name.contains("7jthread"))
            return false;
        while (name.consume_front("Z"))
            continue;
        // What a program writes in its namespace, as to specialise a template, is the program's.
        const llvm::DISubprogram* definition = function.getSubprogram();
        return inStandardLibrary(name) &&
               (definition == nullptr ||
                definition->getFilename().split("include/").second.contains("c++/"));
    }

    bool ConcurrencySymbolClassifier::namesOnlyTheLibrary(const llvm::Function& function)
    {
        thread_local llvm::StringMap<bool> known;
        const auto [answer, first] = known.try_emplace(function.getName(), false);
        if (!first)
            return answer->second;
        static const std::unordered_set<std::string_view> kKnown{
            "std",      "__gnu_cxx", "void",  "auto",    "decltype",
            "operator", "true",      "false", "nullptr", "noexcept"};
        // What follows its own scope, as in std::vector, or a tag of the library's.
        return answer->second = everyWord(writtenName(function),
                                          [](std::string_view word, char before)
                                          {
                                              return before == ':' || before == '~' ||
                                                     before == '[' || isPlainWord(word) ||
                                                     kKnown.contains(word);
                                          });
    }

    namespace
    {
        /// Whether `type`, or what a reference or a pointer of that type leads to, is made of
        /// characters and numbers only, or is one of the library's strings, containers and atomics
        /// of them, which lead to no memory but their own.
        bool isPlainData(llvm::StringRef type)
        {
            static const std::unordered_set<std::string_view> kOwners{"std",
                                                                      "__cxx11",
                                                                      "__1",
                                                                      "basic_string",
                                                                      "char_traits",
                                                                      "allocator",
                                                                      "__new_allocator",
                                                                      "vector",
                                                                      "deque",
                                                                      "list",
                                                                      "map",
                                                                      "set",
                                                                      "unordered_map",
                                                                      "pair",
                                                                      "array",
                                                                      "less",
                                                                      "hash",
                                                                      "unordered_set",
                                                                      "atomic",
                                                                      "equal_to",
                                                                      "__atomic_base",
                                                                      "memory_order"};
            for (const llvm::StringRef ending : {"&", "&", "*", " const"})
                type.consume_back(ending);
            return type.find_first_of("*(&") == llvm::StringRef::npos &&
                   everyWord(type, [](std::string_view word, char)
                             { return isPlainWord(word) || kOwners.contains(word); });
        }
    } // namespace

    bool ConcurrencySymbolClassifier::worksOnPlainData(const llvm::Function& function)
    {
        thread_local llvm::StringMap<bool> known;
        const auto [answer, first] = known.try_emplace(function.getName(), false);
        if (first)
            if (const std::optional<DemangledName>& name = nameOf(function))
                answer->second =
                    isPlainData(name->context) && llvm::all_of(name->parameters, isPlainData);
        return answer->second;
    }

    bool ConcurrencySymbolClassifier::takesPlainData(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const std::optional<std::string_view> type = typeHanded(call, *callee, operand);
        return type.has_value() && isPlainData(type->empty() ? nameOf(*callee)->context : *type);
    }

    bool ConcurrencySymbolClassifier::copiesFrom(const llvm::CallBase& call, unsigned operand)
    {
        if (takesConst(call, operand))
            return true;
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const std::optional<std::string_view> type = typeHanded(call, *callee, operand);
        const bool moved = type.has_value() && type->ends_with("*&&");
        if (!moved && !(type.has_value() && type->ends_with("*&")))
            return false;
        const std::string& base = nameOf(*callee)->base;
        if (base == "make_pair" || base == "make_tuple" || (moved && base == "exchange"))
            return true;
        // The first types a container, a pair or a tuple is made with are those of its elements.
        const auto [scope, held] = llvm::StringRef(nameOf(*callee)->context).split('<');
        const llvm::StringRef made = scope.rsplit(':').second;
        const bool ofAll = made == "pair" || made == "tuple" || made == "optional";
        if (!ofAll && !moved && !llvm::StringRef(base).starts_with("emplace"))
            return false;
        std::vector<std::string> elements = splitList(std::string_view(held));
        if (!ofAll)
            elements.resize(std::min<std::size_t>(elements.size(), made.ends_with("map") ? 2 : 1));
        return !elements.empty() &&
               llvm::all_of(elements, [](const std::string& element)
                            { return element.ends_with('*') || isPlainData(element); });
    }

    bool ConcurrencySymbolClassifier::comparesWith(const llvm::CallBase& call, unsigned operand)
    {
        static const std::unordered_set<std::string_view> kSearches{
            "find",        "count",       "contains", "binary_search", "lower_bound",
            "upper_bound", "equal_range", "remove",   "erase"};
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !takesConst(call, operand) || !nameOf(*callee).has_value() ||
            !kSearches.contains(nameOf(*callee)->base))
            return false;
        // The value to look for comes alone, or after the container or the range.
        const std::vector<std::string>& types = nameOf(*callee)->parameters;
        return types.size() == 1
                   ? leadsToPointers(nameOf(*callee)->context)
                   : (types.size() == 2 || types.size() == 3) && leadsToPointers(types.front());
    }

    bool ConcurrencySymbolClassifier::leadsOn(const llvm::CallBase& call, unsigned operand)
    {
        const llvm::Function* callee = call.getCalledFunction();
        if (callee == nullptr || !isStandardLibrary(*callee))
            return false;
        const llvm::StringRef type = typeHanded(call, *callee, operand).value_or("");
        if (type.empty() || leadsElsewhere(type) || type.contains("_ptr<") ||
            type.contains("reference_wrapper<"))
            return true;
        return type.ends_with("*") || type.ends_with("&") ? !takesConst(call, operand)
                                                          : !isPlainData(type);
    }

    bool ConcurrencySymbolClassifier::keepsNoPointer(const llvm::CallBase& call,
                                                     unsigned operand) const
    {
        if (usedByRuntimeOnly(call, operand) || releasesMemory(call))
            return true;
        const llvm::Function* callee = directCallee(call);
        return callee != nullptr && callee->isDeclaration() &&
               (worksOnWaitedObject(*callee) || isListedLibraryFunction(*callee));
    }

    bool ConcurrencySymbolClassifier::isAsyncSignalUnsafe(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr)
            return false;

        const std::string& canonical = canonicalName(*callee);
        const llvm::StringRef name = canonical;

        // Deliberately short: only calls whose unsafety is not a matter of interpretation. A
        // handler that allocates can deadlock against an interrupted allocation, one that prints
        // can corrupt a stream mid-write, and one that locks can wait on a mutex its own thread
        // already holds. strtok keeps its position in hidden state the interrupted scan is still
        // using; POSIX lists strtok_r as async-signal-safe and leaves strtok out.
        static constexpr std::string_view kUnsafe[] = {
            "malloc",  "calloc",   "realloc", "free",     "exit",   "printf", "fprintf",
            "sprintf", "snprintf", "vprintf", "vfprintf", "puts",   "fputs",  "putchar",
            "fopen",   "fclose",   "fwrite",  "fread",    "strtok",
        };
        for (const std::string_view unsafe : kUnsafe)
        {
            if (matchesPlainSymbol(name, unsafe))
                return true;
        }

        // Operator new and delete, in every spelling the ABI gives them.
        if (name.starts_with("_Znw") || name.starts_with("_Zna") || name.starts_with("_ZdlPv") ||
            name.starts_with("_ZdaPv"))
        {
            return true;
        }

        switch (classify(call))
        {
        case CallKind::PThreadMutexLock:
        case CallKind::PThreadMutexUnlock:
        case CallKind::PThreadMutexTryLock:
        case CallKind::PThreadRwLockAcquire:
        case CallKind::PThreadRwLockTryAcquire:
        case CallKind::PThreadRwLockUnlock:
        case CallKind::StdMutexLock:
        case CallKind::StdMutexUnlock:
        case CallKind::StdMutexTryLock:
        case CallKind::StdLockGuardCtor:
        case CallKind::StdLockGuardDtor:
        case CallKind::CondWaitWithoutPredicate:
        case CallKind::CondWaitWithPredicate:
            return true;
        default:
            return false;
        }
    }

    bool ConcurrencySymbolClassifier::ignoresChildTermination(const llvm::CallBase& call) const
    {
        constexpr unsigned kSignalNumberOperandIndex = 0;
        constexpr unsigned kSignalHandlerOperandIndex = 1;
        // SIGCHLD is not the same number everywhere: 17 on Linux, 20 on the BSDs and Darwin.
        // Both are accepted rather than derived from the target, which would tie this rule to a
        // triple it has no other reason to read.
        constexpr std::int64_t kSigChldNumbers[] = {17, 20};
        // SIG_IGN is the integer 1 given a function-pointer type.
        constexpr std::int64_t kSigIgn = 1;

        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr || call.arg_size() <= kSignalHandlerOperandIndex)
            return false;

        const std::string& canonical = canonicalName(*callee);
        const llvm::StringRef name = canonical;
        if (!matchesPlainSymbol(name, "signal") && !matchesPlainSymbol(name, "bsd_signal") &&
            !matchesPlainSymbol(name, "sigset"))
        {
            return false;
        }

        const auto* signalNumber =
            llvm::dyn_cast<llvm::ConstantInt>(call.getArgOperand(kSignalNumberOperandIndex));
        if (signalNumber == nullptr)
            return false;

        const bool targetsChildTermination =
            std::find(std::begin(kSigChldNumbers), std::end(kSigChldNumbers),
                      signalNumber->getSExtValue()) != std::end(kSigChldNumbers);
        if (!targetsChildTermination)
            return false;

        const auto* handler =
            llvm::dyn_cast<llvm::ConstantExpr>(call.getArgOperand(kSignalHandlerOperandIndex));
        if (handler == nullptr || handler->getOpcode() != llvm::Instruction::IntToPtr)
            return false;

        const auto* handlerValue = llvm::dyn_cast<llvm::ConstantInt>(handler->getOperand(0));
        return handlerValue != nullptr && handlerValue->getSExtValue() == kSigIgn;
    }

    const llvm::Function*
    ConcurrencySymbolClassifier::installedSignalHandler(const llvm::CallBase& call) const
    {
        constexpr unsigned kSignalHandlerOperandIndex = 1;
        constexpr unsigned kSigactionStructOperandIndex = 1;

        const llvm::Function* callee = directCallee(call);
        if (callee == nullptr)
            return nullptr;

        const std::string& canonical = canonicalName(*callee);
        const llvm::StringRef name = canonical;

        if (matchesPlainSymbol(name, "signal") || matchesPlainSymbol(name, "bsd_signal") ||
            matchesPlainSymbol(name, "sigset"))
        {
            if (call.arg_size() <= kSignalHandlerOperandIndex)
                return nullptr;

            return functionBehind(*call.getArgOperand(kSignalHandlerOperandIndex));
        }

        if (!matchesPlainSymbol(name, "sigaction") ||
            call.arg_size() <= kSigactionStructOperandIndex)
            return nullptr;

        // `sigaction` takes the handler inside a struct the caller filled in, so the function
        // appears as a store into that storage rather than as an operand.
        const llvm::Value* action =
            call.getArgOperand(kSigactionStructOperandIndex)->stripPointerCastsAndAliases();
        const auto* storage = llvm::dyn_cast<llvm::AllocaInst>(action);
        if (storage == nullptr)
            return nullptr;

        for (const llvm::User* user : storage->users())
        {
            const llvm::Value* candidate = user;
            if (const auto* gep = llvm::dyn_cast<llvm::GetElementPtrInst>(user))
            {
                for (const llvm::User* nested : gep->users())
                {
                    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(nested))
                    {
                        if (const llvm::Function* handler =
                                functionBehind(*store->getValueOperand()))
                        {
                            return handler;
                        }
                    }
                }
                continue;
            }

            if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(candidate))
            {
                if (const llvm::Function* handler = functionBehind(*store->getValueOperand()))
                    return handler;
            }
        }

        return nullptr;
    }

    namespace
    {
        // Thirty-odd predicates tried in order, each comparing against string literals. What it
        // answers depends on the callee alone, so it belongs once per function rather than once
        // per call site; classify() below remembers the answer.
        CallKind classifyCallee(const llvm::Function& callee)
        {
            const std::string& canonical = canonicalName(callee);
            const llvm::StringRef name = canonical;
            if (matchesPlainSymbol(name, "pthread_create"))
                return CallKind::PThreadCreate;
            if (matchesPlainSymbol(name, "pthread_join"))
                return CallKind::PThreadJoin;
            if (matchesPlainSymbol(name, "pthread_detach"))
                return CallKind::PThreadDetach;
            if (matchesPlainSymbol(name, "fork") || matchesPlainSymbol(name, "vfork"))
                return CallKind::ProcessFork;
            if (matchesPlainSymbol(name, "execl") || matchesPlainSymbol(name, "execlp") ||
                matchesPlainSymbol(name, "execle") || matchesPlainSymbol(name, "execv") ||
                matchesPlainSymbol(name, "execvp") || matchesPlainSymbol(name, "execvpe") ||
                matchesPlainSymbol(name, "execve") || matchesPlainSymbol(name, "posix_spawn") ||
                matchesPlainSymbol(name, "posix_spawnp"))
            {
                return CallKind::ProcessExec;
            }
            if (matchesPlainSymbol(name, "wait") || matchesPlainSymbol(name, "waitpid") ||
                matchesPlainSymbol(name, "waitid") || matchesPlainSymbol(name, "wait3") ||
                matchesPlainSymbol(name, "wait4"))
            {
                return CallKind::ProcessWait;
            }
            if (matchesPlainSymbol(name, "pthread_cond_wait") ||
                matchesPlainSymbol(name, "pthread_cond_timedwait"))
            {
                return CallKind::CondWaitWithoutPredicate;
            }
            if (matchesPlainSymbol(name, "pthread_mutex_lock"))
                return CallKind::PThreadMutexLock;
            if (matchesPlainSymbol(name, "pthread_mutex_unlock"))
                return CallKind::PThreadMutexUnlock;
            if (matchesPlainSymbol(name, "pthread_mutex_trylock") ||
                matchesPlainSymbol(name, "pthread_mutex_timedlock"))
                return CallKind::PThreadMutexTryLock;
            if (matchesPlainSymbol(name, "pthread_rwlock_rdlock") ||
                matchesPlainSymbol(name, "pthread_rwlock_wrlock"))
                return CallKind::PThreadRwLockAcquire;
            if (matchesPlainSymbol(name, "pthread_rwlock_tryrdlock") ||
                matchesPlainSymbol(name, "pthread_rwlock_trywrlock") ||
                matchesPlainSymbol(name, "pthread_rwlock_timedrdlock") ||
                matchesPlainSymbol(name, "pthread_rwlock_timedwrlock"))
                return CallKind::PThreadRwLockTryAcquire;
            if (matchesPlainSymbol(name, "pthread_rwlock_unlock"))
                return CallKind::PThreadRwLockUnlock;
            if (matchesPlainSymbol(name, "pthread_spin_lock"))
                return CallKind::PThreadSpinLock;
            if (matchesPlainSymbol(name, "pthread_spin_unlock"))
                return CallKind::PThreadSpinUnlock;
            if (matchesPlainSymbol(name, "pthread_spin_trylock"))
                return CallKind::PThreadSpinTryLock;
            if (matchesPlainSymbol(name, "pthread_once"))
                return CallKind::PThreadOnce;
            if (matchesPlainSymbol(name, "__cxa_thread_atexit") ||
                matchesPlainSymbol(name, "__cxa_thread_atexit_impl") ||
                matchesPlainSymbol(name, "_tlv_atexit"))
            {
                return CallKind::ThreadExitDestructorRegistration;
            }
            if (matchesPlainSymbol(name, "__cxa_guard_acquire"))
                return CallKind::StaticInitGuardAcquire;
            if (matchesPlainSymbol(name, "__cxa_guard_release") ||
                matchesPlainSymbol(name, "__cxa_guard_abort"))
                return CallKind::StaticInitGuardRelease;
            if (matchesPlainSymbol(name, "pthread_mutex_init"))
                return CallKind::PThreadMutexInit;
            if (matchesPlainSymbol(name, "pthread_mutexattr_settype"))
                return CallKind::PThreadMutexAttrSetType;
            if (isStdJThreadCtor(name))
                return CallKind::StdJThreadCtor;
            if (isStdThreadMove(name))
                return CallKind::StdThreadMove;
            if (isStdThreadCtor(name))
                return CallKind::StdThreadCtor;
            if (isStdThreadJoin(name))
                return CallKind::StdThreadJoin;
            if (isStdThreadDetach(name))
                return CallKind::StdThreadDetach;
            if (isStdThreadDtor(name))
                return CallKind::StdThreadDtor;
            if (isStdMutexTryLock(name))
                return CallKind::StdMutexTryLock;
            if (isStdMutexLock(name))
                return CallKind::StdMutexLock;
            if (isStdMutexUnlock(name))
                return CallKind::StdMutexUnlock;
            if (const std::optional<bool> rechecks = conditionWaitRechecksItself(name);
                rechecks.has_value())
            {
                return *rechecks ? CallKind::CondWaitWithPredicate
                                 : CallKind::CondWaitWithoutPredicate;
            }
            if (isStdLockGuardDtor(name))
                return CallKind::StdLockGuardDtor;
            if (isStdLockGuardCtor(name))
            {
                return isDeferredLockGuardCtor(name) ? CallKind::StdLockGuardDeferredCtor
                                                     : CallKind::StdLockGuardCtor;
            }
            return CallKind::Unknown;
        }
    } // namespace

    CallKind ConcurrencySymbolClassifier::classify(const llvm::CallBase& call) const
    {
        const llvm::Function* callee = directCallee(call);
        return callee != nullptr ? classify(*callee) : CallKind::Unknown;
    }

    CallKind ConcurrencySymbolClassifier::classify(const llvm::Function& callee) const
    {
        const auto cached = classificationCache_.find(&callee);
        if (cached != classificationCache_.end())
            return cached->second;

        const CallKind kind = classifyCallee(callee);
        classificationCache_.emplace(&callee, kind);
        return kind;
    }

    std::string_view ConcurrencySymbolClassifier::toString(CallKind kind)
    {
        switch (kind)
        {
        case CallKind::Unknown:
            return "unknown";
        case CallKind::PThreadCreate:
            return "pthread_create";
        case CallKind::PThreadJoin:
            return "pthread_join";
        case CallKind::PThreadDetach:
            return "pthread_detach";
        case CallKind::PThreadMutexLock:
            return "pthread_mutex_lock";
        case CallKind::PThreadMutexUnlock:
            return "pthread_mutex_unlock";
        case CallKind::PThreadMutexTryLock:
            return "pthread_mutex_trylock";
        case CallKind::PThreadRwLockAcquire:
            return "pthread_rwlock_acquire";
        case CallKind::PThreadRwLockTryAcquire:
            return "pthread_rwlock_tryacquire";
        case CallKind::PThreadRwLockUnlock:
            return "pthread_rwlock_unlock";
        case CallKind::PThreadSpinLock:
            return "pthread_spin_lock";
        case CallKind::PThreadSpinUnlock:
            return "pthread_spin_unlock";
        case CallKind::PThreadSpinTryLock:
            return "pthread_spin_trylock";
        case CallKind::PThreadMutexInit:
            return "pthread_mutex_init";
        case CallKind::PThreadMutexAttrSetType:
            return "pthread_mutexattr_settype";
        case CallKind::StdThreadDtor:
            return "std_thread_dtor";
        case CallKind::StdJThreadCtor:
            return "std_jthread_ctor";
        case CallKind::StdMutexTryLock:
            return "std_mutex_try_lock";
        case CallKind::StdLockGuardCtor:
            return "std_lock_guard_ctor";
        case CallKind::StdLockGuardDeferredCtor:
            return "std_lock_guard_deferred_ctor";
        case CallKind::StdLockGuardDtor:
            return "std_lock_guard_dtor";
        case CallKind::CondWaitWithoutPredicate:
            return "cond_wait_without_predicate";
        case CallKind::CondWaitWithPredicate:
            return "cond_wait_with_predicate";
        case CallKind::ProcessFork:
            return "fork";
        case CallKind::ProcessExec:
            return "exec";
        case CallKind::StaticInitGuardAcquire:
            return "static_init_guard_acquire";
        case CallKind::StaticInitGuardRelease:
            return "static_init_guard_release";
        case CallKind::PThreadOnce:
            return "pthread_once";
        case CallKind::ThreadExitDestructorRegistration:
            return "thread_exit_destructor_registration";
        case CallKind::ProcessWait:
            return "wait";
        case CallKind::StdThreadCtor:
            return "std_thread_ctor";
        case CallKind::StdThreadMove:
            return "std_thread_move";
        case CallKind::StdThreadJoin:
            return "std_thread_join";
        case CallKind::StdThreadDetach:
            return "std_thread_detach";
        case CallKind::StdMutexLock:
            return "std_mutex_lock";
        case CallKind::StdMutexUnlock:
            return "std_mutex_unlock";
        }
        return "unknown";
    }
} // namespace ctrace::concurrency::internal::analysis
