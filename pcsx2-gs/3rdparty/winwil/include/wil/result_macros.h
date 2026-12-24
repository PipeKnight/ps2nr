/enum class SupportedExceptions
{
    Default,      //!< [Default] all well known exceptions (honors g_fResultFailFastUnknownExceptions).
    Known,        //!< [Known] all well known exceptions (including std::exception).
    All,          //!< [All] all exceptions, known or otherwise.
    None,         //!< [None] no exceptions at all, an exception will fail-fast where thrown.
    Thrown,       //!< [Thrown] exceptions thrown by wil only (Platform::Exception^ or ResultException).
    ThrownOrAlloc //!< [ThrownOrAlloc] exceptions thrown by wil (Platform::Exception^ or ResultException) or std::bad_alloc.
};

// Represents the call context information about a given failure
// No constructors, destructors or virtual members should be contained within
struct CallContextInfo
{
    long contextId;        // incrementing ID for this call context (unique across an individual module load within process)
    PCSTR contextName;     // the explicit name given to this context
    PCWSTR contextMessage; // [optional] Message that can be associated with the call context
};

// Represents all context information about a given failure
// No constructors, destructors or virtual members should be contained within
struct FailureInfo
{
    FailureType type;
    FailureFlags flags;
    HRESULT hr;
    NTSTATUS status;
    long failureId;    // incrementing ID for this specific failure (unique across an individual module load within process)
    PCWSTR pszMessage; // Message is only present for _MSG logging (it's the Sprintf message)
    DWORD threadId;    // the thread this failure was originally encountered on
    PCSTR pszCode;     // [debug only] Capture code from the macro
    PCSTR pszFunction; // [debug only] The function name
    PCSTR pszFile;
    unsigned int uLineNumber;
    int cFailureCount;                      // How many failures of 'type' have been reported in this module so far
    PCSTR pszCallContext;                   // General breakdown of the call context stack that generated this failure
    CallContextInfo callContextOriginating; // The outermost (first seen) call context
    CallContextInfo callContextCurrent;     // The most recently seen call context
    PCSTR pszModule;                        // The module where the failure originated
    void* returnAddress;                    // The return address to the point that called the macro
    void* callerReturnAddress;              // The return address of the function that includes the macro
};

//! Created automatically from using WI_DIAGNOSTICS_INFO to provide diagnostics to functions.
//! Note that typically wil hides diagnostics from users under the covers by passing them automatically to functions as parameters
//! hidden behind a macro.  In some cases, the user needs to directly supply these, so this class provides the mechanism for that.
//! We only use this for user-passed content as it can't be directly controlled by RESULT_DIAGNOSTICS_LEVEL to ensure there are no
//! ODR violations (though that variable still controls what parameters within this structure would be available).
struct DiagnosticsInfo
{
    void* returnAddress = nullptr;
    PCSTR file = nullptr;
    PCSTR name = nullptr;
    unsigned short line = 0;

    DiagnosticsInfo() = default;

    __forceinline DiagnosticsInfo(void* returnAddress_, unsigned short line_, PCSTR file_) :
        returnAddress(returnAddress_), file(file_), line(line_)
    {
    }

    __forceinline DiagnosticsInfo(void* returnAddress_, unsigned short line_, PCSTR file_, PCSTR name_) :
        returnAddress(returnAddress_), file(file_), name(name_), line(line_)
    {
    }
};

enum class ErrorReturn
{
    Auto,
    None
};

/// @cond
namespace details
{
    // 'FARPROC' is declared in such a way that it cannot safely be assumed cast-able to other function pointer types.
    // This function helps alleviate warnings that can arise from this
    template <typename FuncPtr>
    inline FuncPtr GetProcAddress(_In_ HMODULE module, _In_ LPCSTR procName) WI_NOEXCEPT
    {
        return reinterpret_cast<FuncPtr>(reinterpret_cast<void (*)()>(::GetProcAddress(module, procName)));
    }
} // namespace details
/// @endcond

// [optionally] Plug in error logging
// Note:  This callback is deprecated.  Please use SetResultTelemetryFallback for telemetry or
// SetResultLoggingCallback for observation.
extern "C" __declspec(selectany) void(__stdcall* g_pfnResultLoggingCallback)(
    _Inout_ wil::FailureInfo* pFailure,
    _Inout_updates_opt_z_(cchDebugMessage) PWSTR pszDebugMessage,
    _Pre_satisfies_(cchDebugMessage > 0) size_t cchDebugMessage) WI_PFN_NOEXCEPT = nullptr;

// [optional]
// This can be explicitly set to control whether or not error messages will be output to OutputDebugString.  It can also
// be set directly from within the debugger to force console logging for debugging purposes.
__declspec(selectany) bool g_fResultOutputDebugString = true;

// [optionally] Allows application to specify a debugger to detect whether a debugger is present.
// Useful for processes that can only be debugged under kernel debuggers where IsDebuggerPresent returns
// false.
__declspec(selectany) bool(__stdcall* g_pfnIsDebuggerPresent)() WI_PFN_NOEXCEPT = nullptr;

// [optionally] Allows forcing WIL to believe a debugger is present. Useful for when a kernel debugger is attached and ::IsDebuggerPresent returns false
__declspec(selectany) bool g_fIsDebuggerPresent = false;

// [optionally] Plug in additional exception-type support (return S_OK when *unable* to remap the exception)
__declspec(selectany) HRESULT(__stdcall* g_pfnResultFromCaughtException)() WI_PFN_NOEXCEPT = nullptr;

// [optionally] Use to configure fast fail of unknown exceptions (turn them off).
__declspec(selectany) bool g_fResultFailFastUnknownExceptions = true;

// [optionally] Set to false to a configure all THROW_XXX macros in C++/CX to throw ResultException rather than Platform::Exception^
__declspec(selectany) bool g_fResultThrowPlatformException = true;

// [optionally] Set to false to a configure all CATCH_ and CAUGHT_ macros to NOT support (fail-fast) std::exception based exceptions (other than std::bad_alloc and wil::ResultException)
__declspec(selectany) bool g_fResultSupportStdException = true;

// [optionally] Set to true to cause a debug break to occur on a result failure
__declspec(selectany) bool g_fBreakOnFailure = false;

// [optionally] customize failfast behavior
__declspec(selectany) bool(__stdcall* g_pfnWilFailFast)(const wil::FailureInfo& info) WI_PFN_NOEXCEPT = nullptr;

/// @cond
namespace details
{
    // True if g_pfnResultLoggingCallback is set (allows cutting off backwards compat calls to the function)
    __declspec(selectany) bool g_resultMessageCallbackSet = false;

    // On Desktop/System WINAPI family: convert NTSTATUS error codes to friendly name strings.
    __declspec(selectany) void(__stdcall* g_pfnFormatNtStatusMsg)(NTSTATUS, PWSTR, DWORD) = nullptr;

    _Success_(true)
    _Ret_range_(dest, destEnd)
    inline PWSTR LogStringPrintf(
        _Out_writes_to_ptr_(destEnd) _Always_(_Post_z_) PWSTR dest,
        _Pre_satisfies_(destEnd >= dest) PCWSTR destEnd,
        _In_ _Printf_format_string_ PCWSTR format,
        ...)
    {
        va_list argList;
        va_start(argList, format);
        StringCchVPrintfW(dest, (destEnd - dest), format, argList);
        return (destEnd == dest) ? dest : (dest + wcslen(dest));
    }
} // namespace details
/// @endcond

// This call generates the default logging string that makes its way to OutputDebugString for
// any particular failure.  This string is also used to associate a failure with a PlatformException^ which
// only allows a single string to be associated with the exception.
inline HRESULT GetFailureLogString(
    _Out_writes_(cchDest) _Always_(_Post_z_) PWSTR pszDest,
    _Pre_satisfies_(cchDest > 0) _In_ size_t cchDest,
    _In_ FailureInfo const& failure) WI_NOEXCEPT
{
    // This function was lenient to empty strings at one point and some callers became dependent on this behavior
    if ((cchDest == 0) || (pszDest == nullptr))
    {
        return S_OK;
    }

    pszDest[0] = L'\0';

    // Call the logging callback (if present) to allow them to generate the debug string that will be pushed to the console
    // or the platform exception object if the caller desires it.
    if ((g_pfnResultLoggingCallback != nullptr) && details::g_resultMessageCallbackSet)
    {
        // older-form callback was a non-const FailureInfo*; conceptually this is const as callers should not be modifying
        g_pfnResultLoggingCallback(const_cast<FailureInfo*>(&failure), pszDest, cchDest);
    }

    // The callback only optionally needs to supply the debug string -- if the callback didn't populate it, yet we still want
    // it for OutputDebugString or exception message, then generate the default string.
    if (pszDest[0] == L'\0')
    {
        PCSTR pszType = ""; // NOLINT(clang-analyzer-deadcode.DeadStores): Good hygiene
        switch (failure.type)
        {
        case FailureType::Exception:
            pszType = "Exception";
            break;
        case FailureType::Return:
            if (WI_IsFlagSet(failure.flags, FailureFlags::NtStatus))
            {
                pszType = "ReturnNt";
            }
            else
            {
                pszType = "ReturnHr";
            }
            break;
        case FailureType::Log:
            if (WI_IsFlagSet(failure.flags, FailureFlags::NtStatus))
            {
                pszType = "LogNt";
            }
            else
            {
                pszType = "LogHr";
            }
            break;
        case FailureType::FailFast:
            pszType = "FailFast";
            break;
        }

        wchar_t szErrorText[256]{};
        LONG errorCode = 0;

        if (WI_IsFlagSet(failure.flags, FailureFlags::NtStatus))
        {
            errorCode = failure.status;
            if (wil::details::g_pfnFormatNtStatusMsg)
            {
                wil::details::g_pfnFormatNtStatusMsg(failure.status, szErrorText, ARRAYSIZE(szErrorText));
            }
        }
        else
        {
            errorCode = failure.hr;
            FormatMessageW(
                FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr,
                failure.hr,
                MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                szErrorText,
                ARRAYSIZE(szErrorText),
                nullptr);
        }

        // %FILENAME(%LINE): %TYPE(%count) tid(%threadid) %HRESULT %SystemMessage
        //     %Caller_MSG [%CODE(%FUNCTION)]

        PWSTR dest = pszDest;
        PCWSTR destEnd = (pszDest + cchDest);

        if (failure.pszFile != nullptr)
        {
            dest = details::LogStringPrintf(
                dest, destEnd, L"%hs(%u)\\%hs!%p: ", failure.pszFile, failure.uLineNumber, failure.pszModule, failure.returnAddress);
        }
        else
        {
            dest = details::LogStringPrintf(dest, destEnd, L"%hs!%p: ", failure.pszModule, failure.returnAddress);
        }

        if (failure.callerReturnAddress != nullptr)
        {
            dest = details::LogStringPrintf(dest, destEnd, L"(caller: %p) ", failure.callerReturnAddress);
        }

        dest = details::LogStringPrintf(
            dest, destEnd, L"%hs(%d) tid(%x) %08X %ws", pszType, failure.cFailureCount, ::GetCurrentThreadId(), errorCode, szErrorText);

        if ((failure.pszMessage != nullptr) || (failure.pszCallContext != nullptr) || (failure.pszFunction != nullptr))
        {
            dest = details::LogStringPrintf(dest, destEnd, L"    ");
            if (failure.pszMessage != nullptr)
            {
                dest = details::LogStringPrintf(dest, destEnd, L"Msg:[%ws] ", failure.pszMessage);
            }
            if (failure.pszCallContext != nullptr)
            {
                dest = details::LogStringPrintf(dest, destEnd, L"CallContext:[%hs] ", failure.pszCallContext);
            }

            if (failure.pszCode != nullptr)
            {
                dest = details::LogStringPrintf(dest, destEnd, L"[%hs(%hs)]\n", failure.pszFunction, failure.pszCode);
            }
            else if (failure.pszFunction != nullptr)
            {
                dest = details::LogStringPrintf(dest, destEnd, L"[%hs]\n", failure.pszFunction);
            }
            else
            {
                dest = details::LogStringPrintf(dest, destEnd, L"\n");
            }
            (void)dest; // Most recent stores are for consistency and debugging
        }
    }

    // Explicitly choosing to return success in the event of truncation... Current callers
    // depend upon it or it would be eliminated.
    return S_OK;
}

/// @cond
namespace details
{
    //! Interface used to wrap up code (generally a lambda or other functor) to run in an exception-managed context where
    //! exceptions or errors can be observed and logged.
    struct IFunctor
    {
        virtual HRESULT Run() = 0;
    };

    //! Used to provide custom behavior when an exception is encountered while executing IFunctor
    struct IFunctorHost
    {
        virtual HRESULT Run(IFunctor& functor) = 0;
        virtual HRESULT ExceptionThrown(void* returnAddress) = 0;
    };

    __declspec(noinline) inline HRESULT NtStatusToHr(NTSTATUS status) WI_NOEXCEPT;
    __declspec(noinline) inline NTSTATUS HrToNtStatus(HRESULT) WI_NOEXCEPT;

    struct ResultStatus
    {
        enum class Kind : unsigned int
        {
            HResult,
            NtStatus
        };

        static ResultStatus FromResult(const HRESULT _hr)
        {
            return {_hr, wil::details::HrToNtStatus(_hr), Kind::HResult};
        }
        static ResultStatus FromStatus(const NTSTATUS _status)
        {
            return {wil::details::NtStatusToHr(_status), _status, Kind::NtStatus};
        }
        static ResultStatus FromFailureInfo(const FailureInfo& _failure)
        {
            return {_failure.hr, _failure.status, WI_IsFlagSet(_failure.flags, FailureFlags::NtStatus) ? Kind::NtStatus : Kind::HResult};
        }
        HRESULT hr = S_OK;
        NTSTATUS status = STATUS_SUCCESS;
        Kind kind = Kind::NtStatus;
    };

    // Fallback telemetry provider callback (set with wil::SetResultTelemetryFallback)
    __declspec(selectany) void(__stdcall* g_pfnTelemetryCallback)(bool alreadyReported, wil::FailureInfo const& failure) WI_PFN_NOEXCEPT = nullptr;

    // Result.h plug-in (WIL use only)
    __declspec(selectany) void(__stdcall* g_pfnNotifyFailure)(_Inout_ FailureInfo* pFailure) WI_PFN_NOEXCEPT = nullptr;
    __declspec(selectany) void(__stdcall* g_pfnGetContextAndNotifyFailure)(
        _Inout_ FailureInfo* pFailure,
        _Out_writes_(callContextStringLength) _Post_z_ PSTR callContextString,
        _Pre_satisfies_(callContextStringLength > 0) size_t callContextStringLength) WI_PFN_NOEXCEPT = nullptr;

    // Observe all errors flowing through the system with this callback (set with wil::SetResultLoggingCallback); use with custom logging
    __declspec(selectany) void(__stdcall* g_pfnLoggingCallback)(wil::FailureInfo const& failure) WI_PFN_NOEXCEPT = nullptr;

    // Desktop/System Only:  Module fetch function (automatically setup)
    __declspec(selectany) PCSTR(__stdcall* g_pfnGetModuleName)() WI_PFN_NOEXCEPT = nullptr;

    // Desktop/System Only:  Retrieve address offset and modulename
    __declspec(selectany) bool(__stdcall* g_pfnGetModuleInformation)(
        void* address, _Out_opt_ unsigned int* addressOffset, _Out_writes_bytes_opt_(size) char* name, size_t size) WI_PFN_NOEXCEPT = nullptr;

    // Called with the expectation that the program will terminate when called inside of a loader callout.
    // Desktop/System Only: Automatically setup when building Windows (BUILD_WINDOWS defined)
    __declspec(selectany) void(__stdcall* g_pfnFailFastInLoaderCallout)() WI_PFN_NOEXCEPT = nullptr;

    // Called to translate an NTSTATUS value to a Win32 error code
    // Desktop/System Only: Automatically setup when building Windows (BUILD_WINDOWS defined)
    __declspec(selectany) ULONG(__stdcall* g_pfnRtlNtStatusToDosErrorNoTeb)(NTSTATUS) WI_PFN_NOEXCEPT = nullptr;

    // Desktop/System Only: Call to DebugBreak
    __declspec(selectany) void(__stdcall* g_pfnDebugBreak)() WI_PFN_NOEXCEPT = nullptr;

    // Called to determine whether or not termination is happening
    // Desktop/System Only: Automatically setup when building Windows (BUILD_WINDOWS defined)
    __declspec(selectany) BOOLEAN(__stdcall* g_pfnDllShutdownInProgress)() WI_PFN_NOEXCEPT = nullptr;
    __declspec(selectany) bool g_processShutdownInProgress = false;

    // On Desktop/System WINAPI family: dynalink RaiseFailFastException because we may encounter modules
    // that do not have RaiseFailFastException in kernelbase.  UWP apps will directly link.
    __declspec(selectany) void(__stdcall* g_pfnRaiseFailFastException)(PEXCEPTION_RECORD, PCONTEXT, DWORD) = nullptr;

    // Exception-based compiled additions
    __declspec(selectany) HRESULT(__stdcall* g_pfnRunFunctorWithExceptionFilter)(IFunctor& functor, IFunctorHost& host, void* returnAddress) = nullptr;
    __declspec(selectany) void(__stdcall* g_pfnRethrow)() = nullptr;
    __declspec(selectany) void(__stdcall* g_pfnThrowResultException)(const FailureInfo& failure) = nullptr;
    extern "C" __declspec(selectany) ResultStatus(__stdcall* g_pfnResultFromCaughtExceptionInternal)(
        _Out_writes_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars,
        _Out_ bool* isNormalized) WI_PFN_NOEXCEPT = nullptr;

    // C++/WinRT additions
    extern "C" __declspec(selectany) HRESULT(__stdcall* g_pfnResultFromCaughtException_CppWinRt)(
        _Out_writes_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars,
        _Out_ bool* isNormalized) WI_PFN_NOEXCEPT = nullptr;

    // C++/cx compiled additions
    extern "C" __declspec(selectany) void(__stdcall* g_pfnThrowPlatformException)(FailureInfo const& failure, PCWSTR debugString) = nullptr;
    extern "C" __declspec(selectany) _Always_(_Post_satisfies_(return < 0)) HRESULT(__stdcall* g_pfnResultFromCaughtException_WinRt)(
        _Inout_updates_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars,
        _Out_ bool* isNormalized) WI_PFN_NOEXCEPT = nullptr;
    __declspec(selectany) _Always_(_Post_satisfies_(return < 0)) HRESULT(__stdcall* g_pfnResultFromKnownExceptions_WinRt)(
        const DiagnosticsInfo& diagnostics, void* returnAddress, SupportedExceptions supported, IFunctor& functor) = nullptr;

    // Plugin to call RoOriginateError (WIL use only)
    __declspec(selectany) void(__stdcall* g_pfnOriginateCallback)(wil::FailureInfo const& failure) WI_PFN_NOEXCEPT = nullptr;

    // Plugin to call RoFailFastWithErrorContext (WIL use only)
    __declspec(selectany) void(__stdcall* g_pfnFailfastWithContextCallback)(wil::FailureInfo const& failure) WI_PFN_NOEXCEPT = nullptr;

    // Allocate and disown the allocation so that Appverifier does not complain about a false leak
    inline PVOID ProcessHeapAlloc(_In_ DWORD flags, _In_ size_t size) WI_NOEXCEPT
    {
        const HANDLE processHeap = ::GetProcessHeap();
        const PVOID allocation = ::HeapAlloc(processHeap, flags, size);

        static bool fetchedRtlDisownModuleHeapAllocation = false;
        static NTSTATUS(__stdcall * pfnRtlDisownModuleHeapAllocation)(HANDLE, PVOID) WI_PFN_NOEXCEPT = nullptr;

        if (pfnRtlDisownModuleHeapAllocation)
        {
            (void)pfnRtlDisownModuleHeapAllocation(processHeap, allocation);
        }
        else if (!fetchedRtlDisownModuleHeapAllocation)
        {
            if (auto ntdllModule = ::GetModuleHandleW(L"ntdll.dll"))
            {
                pfnRtlDisownModuleHeapAllocation =
                    details::GetProcAddress<decltype(pfnRtlDisownModuleHeapAllocation)>(ntdllModule, "RtlDisownModuleHeapAllocation");
            }
            fetchedRtlDisownModuleHeapAllocation = true;

            if (pfnRtlDisownModuleHeapAllocation)
            {
                (void)pfnRtlDisownModuleHeapAllocation(processHeap, allocation);
            }
        }

        return allocation;
    }

    enum class ReportFailureOptions
    {
        None = 0x00,
        ForcePlatformException = 0x01,
        MayRethrow = 0x02,
    };
    DEFINE_ENUM_FLAG_OPERATORS(ReportFailureOptions);

    template <typename TFunctor>
    using functor_return_type = decltype((*static_cast<TFunctor*>(nullptr))());

    template <typename TFunctor>
    struct functor_wrapper_void : public IFunctor
    {
    private:
        TFunctor&& functor;

    public:
        functor_wrapper_void(TFunctor&& functor_) : functor(wistd::forward<TFunctor>(functor_))
        {
        }
#pragma warning(push)
#pragma warning(disable : 4702) // https://github.com/Microsoft/wil/issues/2
        HRESULT Run() override
        {
            functor();
            return S_OK;
        }
#pragma warning(pop)
    };

    template <typename TFunctor>
    struct functor_wrapper_HRESULT : public IFunctor
    {
    private:
        TFunctor&& functor;

    public:
        functor_wrapper_HRESULT(TFunctor& functor_) : functor(wistd::forward<TFunctor>(functor_))
        {
        }
        HRESULT Run() override
        {
            return functor();
        }
    };

    template <typename TFunctor, typename TReturn>
    struct functor_wrapper_other : public IFunctor
    {
    private:
        TFunctor&& functor;
        TReturn& retVal;

    public:
        functor_wrapper_other(TFunctor& functor_, TReturn& retval_) : functor(wistd::forward<TFunctor>(functor_)), retVal(retval_)
        {
        }
#pragma warning(push)
#pragma warning(disable : 4702) // https://github.com/Microsoft/wil/issues/2
        HRESULT Run() override
        {
            retVal = functor();
            return S_OK;
        }
#pragma warning(pop)
    };

    struct tag_return_void : public wistd::integral_constant<size_t, 0>
    {
        template <typename TFunctor>
        using functor_wrapper = functor_wrapper_void<TFunctor>;
    };

    struct tag_return_HRESULT : public wistd::integral_constant<size_t, 1>
    {
        template <typename TFunctor>
        using functor_wrapper = functor_wrapper_HRESULT<TFunctor>;
    };

    struct tag_return_other : public wistd::integral_constant<size_t, 2>
    {
        template <typename TFunctor, typename TReturn>
        using functor_wrapper = functor_wrapper_other<TFunctor, TReturn>;
    };

    // type-trait to help discover the return type of a functor for tag/dispatch.

    template <ErrorReturn errorReturn, typename T>
    struct return_type
    {
        using type = tag_return_other;
    };

    template <>
    struct return_type<ErrorReturn::Auto, HRESULT>
    {
        using type = tag_return_HRESULT;
    };

    template <>
    struct return_type<ErrorReturn::Auto, void>
    {
        using type = tag_return_void;
    };

    template <>
    struct return_type<ErrorReturn::None, void>
    {
        using type = tag_return_void;
    };

    template <ErrorReturn errorReturn, typename Functor>
    using functor_tag = typename return_type<errorReturn, functor_return_type<Functor>>::type;

    // Forward declarations to enable use of fail fast and reporting internally...
    namespace __R_NS_NAME
    {
        _Post_satisfies_(return == hr) __R_DIRECT_METHOD(HRESULT, Log_Hr)(__R_DIRECT_FN_PARAMS HRESULT hr) WI_NOEXCEPT;
        _Post_satisfies_(return == hr)
            __R_DIRECT_METHOD(HRESULT, Log_HrMsg)(__R_DIRECT_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT;
        _Post_satisfies_(return == err)
            __R_DIRECT_METHOD(DWORD, Log_Win32Msg)(__R_DIRECT_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT;
    } // namespace __R_NS_NAME
    namespace __RFF_NS_NAME
    {
        __RFF_DIRECT_NORET_METHOD(void, FailFast_Unexpected)(__RFF_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT;
        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_If)(__RFF_CONDITIONAL_FN_PARAMS bool condition) WI_NOEXCEPT;
        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_HrIf)(__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition) WI_NOEXCEPT;
        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_IfFalse)(__RFF_CONDITIONAL_FN_PARAMS bool condition) WI_NOEXCEPT;
        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFastImmediate_If)(bool condition) WI_NOEXCEPT;
    } // namespace __RFF_NS_NAME

    RESULT_NORETURN inline void __stdcall WilFailFast(const FailureInfo& failure);
    inline void LogFailure(
        __R_FN_PARAMS_FULL,
        FailureType type,
        const ResultStatus& resultPair,
        _In_opt_ PCWSTR message,
        bool fWantDebugString,
        _Out_writes_(debugStringSizeChars) _Post_z_ PWSTR debugString,
        _Pre_satisfies_(debugStringSizeChars > 0) size_t debugStringSizeChars,
        _Out_writes_(callContextStringSizeChars) _Post_z_ PSTR callContextString,
        _Pre_satisfies_(callContextStringSizeChars > 0) size_t callContextStringSizeChars,
        FailureFlags flags,
        _Out_ FailureInfo* failure) WI_NOEXCEPT;

    __declspec(noinline) inline void ReportFailure(
        __R_FN_PARAMS_FULL,
        FailureType type,
        const ResultStatus& resultPair,
        _In_opt_ PCWSTR message = nullptr,
        ReportFailureOptions options = ReportFailureOptions::None);
    template <FailureType, bool = false>
    __declspec(noinline) inline void ReportFailure_Base(
        __R_FN_PARAMS_FULL,
        const ResultStatus& resultPair,
        _In_opt_ PCWSTR message = nullptr,
        ReportFailureOptions options = ReportFailureOptions::None,
        FailureFlags flags = FailureFlags::None);
    template <FailureType>
    inline void ReportFailure_ReplaceMsg(__R_FN_PARAMS_FULL, HRESULT hr, _Printf_format_string_ PCSTR formatString, ...);
    __declspec(noinline) inline void ReportFailure_Hr(__R_FN_PARAMS_FULL, FailureType type, HRESULT hr);
    template <FailureType>
    __declspec(noinline) inline void ReportFailure_Hr(__R_FN_PARAMS_FULL, HRESULT hr, FailureFlags flags = FailureFlags::None);
    template <FailureType>
    __declspec(noinline) inline HRESULT ReportFailure_CaughtException(
        __R_FN_PARAMS_FULL, SupportedExceptions supported = SupportedExceptions::Default);

//*****************************************************************************
// Fail fast helpers (for use only internally to WIL)
//*****************************************************************************

/// @cond
#define __FAIL_FAST_ASSERT__(condition) \
    do \
    { \
        if (!(condition)) \
        { \
            __RFF_FN(FailFast_Unexpected)(__RFF_INFO_ONLY(#condition)); \
        } \
    } while ((void)0, 0)
#define __FAIL_FAST_IMMEDIATE_ASSERT__(condition) \
    do \
    { \
        if (!(condition)) \
        { \
            wil::FailureInfo failure{}; \
            wil::details::WilFailFast(failure); \
        } \
    } while ((void)0, 0)
#define __FAIL_FAST_ASSERT_WIN32_BOOL_FALSE__(condition) \
    __RFF_FN(FailFast_IfWin32BoolFalse)(__RFF_INFO(#condition) wil::verify_BOOL(condition))

    // A simple ref-counted buffer class.  The interface is very similar to shared_ptr<>, only it manages
    // an allocated buffer and maintains the size.

    class shared_buffer
    {
    public:
        shared_buffer() WI_NOEXCEPT : m_pCopy(nullptr), m_size(0)
        {
        }

        shared_buffer(shared_buffer const& other) WI_NOEXCEPT : m_pCopy(nullptr), m_size(0)
        {
            assign(other.m_pCopy, other.m_size);
        }

        shared_buffer(shared_buffer&& other) WI_NOEXCEPT : m_pCopy(other.m_pCopy), m_size(other.m_size)
        {
            other.m_pCopy = nullptr;
            other.m_size = 0;
        }

        ~shared_buffer() WI_NOEXCEPT
        {
            reset();
        }

        shared_buffer& operator=(shared_buffer const& other) WI_NOEXCEPT
        {
            if (this != wistd::addressof(other))
            {
                assign(other.m_pCopy, other.m_size);
            }
            return *this;
        }

        shared_buffer& operator=(shared_buffer&& other) WI_NOEXCEPT
        {
            if (this != wistd::addressof(other))
            {
                reset();
                m_pCopy = other.m_pCopy;
                m_size = other.m_size;
                other.m_pCopy = nullptr;
                other.m_size = 0;
            }
            return *this;
        }

        void reset() WI_NOEXCEPT
        {
            if (m_pCopy != nullptr)
            {
                if (0 == ::InterlockedDecrementRelease(m_pCopy))
                {
                    WIL_FreeMemory(m_pCopy);
                }
                m_pCopy = nullptr;
                m_size = 0;
            }
        }

        bool create(_In_reads_bytes_opt_(cbData) void const* pData, size_t cbData) WI_NOEXCEPT
        {
            if (cbData == 0)
            {
                reset();
                return true;
            }

            long* pCopyRefCount = reinterpret_cast<long*>(WIL_AllocateMemory(sizeof(long) + cbData));
            if (pCopyRefCount == nullptr)
            {
                return false;
            }

            *pCopyRefCount = 0;
            if (pData != nullptr)
            {
                memcpy_s(pCopyRefCount + 1, cbData, pData, cbData); // +1 to advance past sizeof(long) counter
            }
            assign(pCopyRefCount, cbData);
            return true;
        }

        bool create(size_t cbData) WI_NOEXCEPT
        {
            return create(nullptr, cbData);
        }

        WI_NODISCARD void* get(_Out_opt_ size_t* pSize = nullptr) const WI_NOEXCEPT
        {
            if (pSize != nullptr)
            {
                *pSize = m_size;
            }
            return (m_pCopy == nullptr) ? nullptr : (m_pCopy + 1);
        }

        WI_NODISCARD size_t size() const WI_NOEXCEPT
        {
            return m_size;
        }

        WI_NODISCARD explicit operator bool() const WI_NOEXCEPT
        {
            return (m_pCopy != nullptr);
        }

        WI_NODISCARD bool unique() const WI_NOEXCEPT
        {
            return ((m_pCopy != nullptr) && (*m_pCopy == 1));
        }

    private:
        long* m_pCopy; // pointer to allocation: refcount + data
        size_t m_size; // size of the data from m_pCopy

        void assign(_In_opt_ long* pCopy, size_t cbSize) WI_NOEXCEPT
        {
            reset();
            if (pCopy != nullptr)
            {
                m_pCopy = pCopy;
                m_size = cbSize;
                ::InterlockedIncrementNoFence(m_pCopy);
            }
        }
    };

    inline shared_buffer make_shared_buffer_nothrow(_In_reads_bytes_opt_(countBytes) void* pData, size_t countBytes) WI_NOEXCEPT
    {
        shared_buffer buffer;
        buffer.create(pData, countBytes);
        return buffer;
    }

    inline shared_buffer make_shared_buffer_nothrow(size_t countBytes) WI_NOEXCEPT
    {
        shared_buffer buffer;
        buffer.create(countBytes);
        return buffer;
    }

    // A small mimic of the STL shared_ptr class, but unlike shared_ptr, a pointer is not attached to the class, but is
    // always simply contained within (it cannot be attached or detached).

    template <typename object_t>
    class shared_object
    {
    public:
        shared_object() WI_NOEXCEPT : m_pCopy(nullptr)
        {
        }

        shared_object(shared_object const& other) WI_NOEXCEPT : m_pCopy(other.m_pCopy)
        {
            if (m_pCopy != nullptr)
            {
                ::InterlockedIncrementNoFence(&m_pCopy->m_refCount);
            }
        }

        shared_object(shared_object&& other) WI_NOEXCEPT : m_pCopy(other.m_pCopy)
        {
            other.m_pCopy = nullptr;
        }

        ~shared_object() WI_NOEXCEPT
        {
            reset();
        }

        shared_object& operator=(shared_object const& other) WI_NOEXCEPT
        {
            if (this != wistd::addressof(other))
            {
                reset();
                m_pCopy = other.m_pCopy;
                if (m_pCopy != nullptr)
                {
                    ::InterlockedIncrementNoFence(&m_pCopy->m_refCount);
                }
            }
            return *this;
        }

        shared_object& operator=(shared_object&& other) WI_NOEXCEPT
        {
            if (this != wistd::addressof(other))
            {
                reset();
                m_pCopy = other.m_pCopy;
                other.m_pCopy = nullptr;
            }
            return *this;
        }

        void reset() WI_NOEXCEPT
        {
            if (m_pCopy != nullptr)
            {
                if (0 == ::InterlockedDecrementRelease(&m_pCopy->m_refCount))
                {
                    delete m_pCopy;
                }
                m_pCopy = nullptr;
            }
        }

        bool create()
        {
            RefAndObject* pObject = new (std::nothrow) RefAndObject();
            if (pObject == nullptr)
            {
                return false;
            }
            reset();
            m_pCopy = pObject;
            return true;
        }

        template <typename param_t>
        bool create(param_t&& param1)
        {
            RefAndObject* pObject = new (std::nothrow) RefAndObject(wistd::forward<param_t>(param1));
            if (pObject == nullptr)
            {
                return false;
            }
            reset();
            m_pCopy = pObject;
            return true;
        }

        WI_NODISCARD object_t* get() const WI_NOEXCEPT
        {
            return (m_pCopy == nullptr) ? nullptr : &m_pCopy->m_object;
        }

        WI_NODISCARD explicit operator bool() const WI_NOEXCEPT
        {
            return (m_pCopy != nullptr);
        }

        WI_NODISCARD bool unique() const WI_NOEXCEPT
        {
            return ((m_pCopy != nullptr) && (m_pCopy->m_refCount == 1));
        }

        WI_NODISCARD object_t* operator->() const WI_NOEXCEPT
        {
            return get();
        }

    private:
        struct RefAndObject
        {
            long m_refCount;
            object_t m_object;

            RefAndObject() : m_refCount(1), m_object()
            {
            }

            template <typename param_t> // NOLINTNEXTLINE(bugprone-forwarding-reference-overload): Internal type
            RefAndObject(param_t&& param1) : m_refCount(1), m_object(wistd::forward<param_t>(param1))
            {
            }
        };

        RefAndObject* m_pCopy;
    };

    // The following functions are basically the same, but are kept separated to:
    // 1) Provide a unique count and last error code per-type
    // 2) Avoid merging the types to allow easy debugging (breakpoints, conditional breakpoints based
    //      upon count of errors from a particular type, etc)
    __WI_PUSH_WARNINGS
#if __clang_major__ >= 13
    __WI_CLANG_DISABLE_WARNING(-Wunused-but-set-variable) // s_hrErrorLast used for debugging. We intentionally only assign to it
#endif
    __WI_MSVC_DISABLE_WARNING(4746) // s_hrErrorLast' is subject to /volatile:<iso|ms> setting; consider using __iso_volatile_load/store intrinsic functions

    __declspec(noinline) inline int RecordException(HRESULT hr) WI_NOEXCEPT
    {
        static HRESULT volatile s_hrErrorLast = S_OK;
        static long volatile s_cErrorCount = 0;
        s_hrErrorLast = hr;
        return ::InterlockedIncrementNoFence(&s_cErrorCount);
    }

    __declspec(noinline) inline int RecordReturn(HRESULT hr) WI_NOEXCEPT
    {
        static HRESULT volatile s_hrErrorLast = S_OK;
        static long volatile s_cErrorCount = 0;
        s_hrErrorLast = hr;
        return ::InterlockedIncrementNoFence(&s_cErrorCount);
    }

    __declspec(noinline) inline int RecordLog(HRESULT hr) WI_NOEXCEPT
    {
        static HRESULT volatile s_hrErrorLast = S_OK;
        static long volatile s_cErrorCount = 0;
        s_hrErrorLast = hr;
        return ::InterlockedIncrementNoFence(&s_cErrorCount);
    }

    __declspec(noinline) inline int RecordFailFast(HRESULT hr) WI_NOEXCEPT
    {
        static HRESULT volatile s_hrErrorLast = S_OK;
        s_hrErrorLast = hr;
        return 1;
    }
    __WI_POP_WARNINGS

    inline RESULT_NORETURN void __stdcall WilRaiseFailFastException(_In_ PEXCEPTION_RECORD exr, _In_opt_ PCONTEXT ctxt, _In_ DWORD flags)
    {
        // if we managed to load the pointer either through WilDynamicRaiseFailFastException (PARTITION_DESKTOP etc.)
        // or via direct linkage (e.g. UWP apps), then use it.
        if (g_pfnRaiseFailFastException)
        {
            g_pfnRaiseFailFastException(exr, ctxt, flags);
        }
        // if not, as a best effort, we are just going to call the intrinsic.
        __fastfail(FAST_FAIL_FATAL_APP_EXIT);
    }

#if WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP | WINAPI_PARTITION_SYSTEM)
    inline bool __stdcall GetModuleInformation(
        _In_opt_ void* address, _Out_opt_ unsigned int* addressOffset, _Out_writes_bytes_opt_(size) char* name, size_t size) WI_NOEXCEPT
    {
        HMODULE hModule = nullptr;
        if (address && !GetModuleHandleExW(
                           GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<PCWSTR>(address),
                           &hModule))
        {
            assign_to_opt_param(addressOffset, 0U);
            return false;
        }
        if (addressOffset)
        {
            *addressOffset =
                address ? static_cast<unsigned int>(static_cast<unsigned char*>(address) - reinterpret_cast<unsigned char*>(hModule))
                        : 0;
        }
        if (name)
        {
            char modulePath[MAX_PATH];
            if (!GetModuleFileNameA(hModule, modulePath, ARRAYSIZE(modulePath)))
            {
                return false;
            }

            PCSTR start = modulePath + strlen(modulePath);
            while ((start > modulePath) && (*(start - 1) != '\\'))
            {
                start--;
            }
            StringCchCopyA(name, size, start);
        }
        return true;
    }

    __WI_PUSH_WARNINGS
    __WI_MSVC_DISABLE_WARNING(4746) // s_fModuleValid' is subject to /volatile:<iso|ms> setting; consider using __iso_volatile_load/store intrinsic functions
    inline PCSTR __stdcall GetCurrentModuleName() WI_NOEXCEPT
    {
        static char s_szModule[64] = {};
        static volatile bool s_fModuleValid = false;
        if (!s_fModuleValid) // Races are acceptable
        {
            GetModuleInformation(reinterpret_cast<void*>(&RecordFailFast), nullptr, s_szModule, ARRAYSIZE(s_szModule));
            s_fModuleValid = true;
        }
        return s_szModule;
    }
    __WI_POP_WARNINGS

    inline void __stdcall DebugBreak() WI_NOEXCEPT
    {
        ::DebugBreak();
    }

    inline void __stdcall WilDynamicLoadRaiseFailFastException(_In_ PEXCEPTION_RECORD exr, _In_ PCONTEXT ctxt, _In_ DWORD flags)
    {
        auto k32handle = GetModuleHandleW(L"kernelbase.dll");
        _Analysis_assume_(k32handle != nullptr);
        auto pfnRaiseFailFastException =
            details::GetProcAddress<decltype(WilDynamicLoadRaiseFailFastException)*>(k32handle, "RaiseFailFastException");
        if (pfnRaiseFailFastException)
        {
            pfnRaiseFailFastException(exr, ctxt, flags);
        }
    }
#endif // WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP | WINAPI_PARTITION_SYSTEM)

    inline bool __stdcall GetModuleInformationFromAddress(
        _In_opt_ void* address, _Out_opt_ unsigned int* addressOffset, _Out_writes_bytes_opt_(size) char* buffer, size_t size) WI_NOEXCEPT
    {
        if (size > 0)
        {
            assign_to_opt_param(buffer, '\0');
        }
        if (addressOffset)
        {
            *addressOffset = 0;
        }
        if (g_pfnGetModuleInformation)
        {
            return g_pfnGetModuleInformation(address, addressOffset, buffer, size);
        }
        return false;
    }

    __declspec(noinline) inline HRESULT NtStatusToHr(NTSTATUS status) WI_NOEXCEPT
    {
        // The following conversions are the only known incorrect mappings in RtlNtStatusToDosErrorNoTeb
        if (SUCCEEDED_NTSTATUS(status))
        {
            // All successful status codes have only one hresult equivalent, S_OK
            return S_OK;
        }
        if (status == static_cast<NTSTATUS>(STATUS_NO_MEMORY))
        {
            // RtlNtStatusToDosErrorNoTeb maps STATUS_NO_MEMORY to the less popular of two Win32 no memory error codes resulting in an unexpected mapping
            return E_OUTOFMEMORY;
        }

        if (g_pfnRtlNtStatusToDosErrorNoTeb != nullptr)
        {
            DWORD err = g_pfnRtlNtStatusToDosErrorNoTeb(status);

            // ERROR_MR_MID_NOT_FOUND indicates a bug in the originator of the error (failure to add a mapping to the Win32 error codes).
            // There are known instances of this bug which are unlikely to be fixed soon, and it's always possible that additional instances
            // could be added in the future. In these cases, it's better to use HRESULT_FROM_NT rather than returning a meaningless error.
            if ((err != 0) && (err != ERROR_MR_MID_NOT_FOUND))
            {
                return __HRESULT_FROM_WIN32(err);
            }
        }

        return HRESULT_FROM_NT(status);
    }

    __declspec(noinline) inline NTSTATUS HrToNtStatus(HRESULT hr) WI_NOEXCEPT
    {
        // Constants taken from ntstatus.h
        static constexpr NTSTATUS WIL_STATUS_INVALID_PARAMETER = static_cast<NTSTATUS>(0xC000000D);
        static constexpr NTSTATUS WIL_STATUS_INTERNAL_ERROR = static_cast<NTSTATUS>(0xC00000E5);
        static constexpr NTSTATUS WIL_STATUS_INTEGER_OVERFLOW = static_cast<NTSTATUS>(0xC0000095);
        static constexpr NTSTATUS WIL_STATUS_OBJECT_PATH_NOT_FOUND = static_cast<NTSTATUS>(0xC000003A);
        static constexpr NTSTATUS WIL_STATUS_OBJECT_NAME_NOT_FOUND = static_cast<NTSTATUS>(0xC0000034);
        static constexpr NTSTATUS WIL_STATUS_NOT_IMPLEMENTED = static_cast<NTSTATUS>(0xC0000002);
        static constexpr NTSTATUS WIL_STATUS_BUFFER_OVERFLOW = static_cast<NTSTATUS>(0x80000005);
        static constexpr NTSTATUS WIL_STATUS_IMPLEMENTATION_LIMIT = static_cast<NTSTATUS>(0xC000042B);
        static constexpr NTSTATUS WIL_STATUS_NO_MORE_MATCHES = static_cast<NTSTATUS>(0xC0000273);
        static constexpr NTSTATUS WIL_STATUS_ILLEGAL_CHARACTER = static_cast<NTSTATUS>(0xC0000161);
        static constexpr NTSTATUS WIL_STATUS_UNDEFINED_CHARACTER = static_cast<NTSTATUS>(0xC0000163);
        static constexpr NTSTATUS WIL_STATUS_BUFFER_TOO_SMALL = static_cast<NTSTATUS>(0xC0000023);
        static constexpr NTSTATUS WIL_STATUS_DISK_FULL = static_cast<NTSTATUS>(0xC000007F);
        static constexpr NTSTATUS WIL_STATUS_OBJECT_NAME_INVALID = static_cast<NTSTATUS>(0xC0000033);
        static constexpr NTSTATUS WIL_STATUS_DLL_NOT_FOUND = static_cast<NTSTATUS>(0xC0000135);
        static constexpr NTSTATUS WIL_STATUS_REVISION_MISMATCH = static_cast<NTSTATUS>(0xC0000059);
        static constexpr NTSTATUS WIL_STATUS_XML_PARSE_ERROR = static_cast<NTSTATUS>(0xC000A083);
        static constexpr HRESULT WIL_E_FAIL = static_cast<HRESULT>(0x80004005);

        NTSTATUS status = STATUS_SUCCESS;

        switch (hr)
        {
        case S_OK:
            status = STATUS_SUCCESS;
            break;
        case E_INVALIDARG:
            status = WIL_STATUS_INVALID_PARAMETER;
            break;
        case __HRESULT_FROM_WIN32(ERROR_INTERNAL_ERROR):
            status = WIL_STATUS_INTERNAL_ERROR;
            break;
        case E_OUTOFMEMORY:
            status = STATUS_NO_MEMORY;
            break;
        case __HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW):
            status = WIL_STATUS_INTEGER_OVERFLOW;
            break;
        case __HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND):
            status = WIL_STATUS_OBJECT_PATH_NOT_FOUND;
            break;
        case __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND):
            status = WIL_STATUS_OBJECT_NAME_NOT_FOUND;
            break;
        case __HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION):
            status = WIL_STATUS_NOT_IMPLEMENTED;
            break;
        case __HRESULT_FROM_WIN32(ERROR_MORE_DATA):
            status = WIL_STATUS_BUFFER_OVERFLOW;
            break;
        case __HRESULT_FROM_WIN32(ERROR_IMPLEMENTATION_LIMIT):
            status = WIL_STATUS_IMPLEMENTATION_LIMIT;
            break;
        case __HRESULT_FROM_WIN32(ERROR_NO_MORE_MATCHES):
            status = WIL_STATUS_NO_MORE_MATCHES;
            break;
        case __HRESULT_FROM_WIN32(ERROR_ILLEGAL_CHARACTER):
            status = WIL_STATUS_ILLEGAL_CHARACTER;
            break;
        case __HRESULT_FROM_WIN32(ERROR_UNDEFINED_CHARACTER):
            status = WIL_STATUS_UNDEFINED_CHARACTER;
            break;
        case __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER):
            status = WIL_STATUS_BUFFER_TOO_SMALL;
            break;
        case __HRESULT_FROM_WIN32(ERROR_DISK_FULL):
            status = WIL_STATUS_DISK_FULL;
            break;
        case __HRESULT_FROM_WIN32(ERROR_INVALID_NAME):
            status = WIL_STATUS_OBJECT_NAME_INVALID;
            break;
        case __HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND):
            status = WIL_STATUS_DLL_NOT_FOUND;
            break;
        case __HRESULT_FROM_WIN32(ERROR_OLD_WIN_VERSION):
            status = WIL_STATUS_REVISION_MISMATCH;
            break;
        case WIL_E_FAIL:
            status = STATUS_UNSUCCESSFUL;
            break;
        case __HRESULT_FROM_WIN32(ERROR_XML_PARSE_ERROR):
            status = WIL_STATUS_XML_PARSE_ERROR;
            break;
        case __HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION):
            status = STATUS_NONCONTINUABLE_EXCEPTION;
            break;
        default:
            if ((hr & FACILITY_NT_BIT) != 0)
            {
                status = (hr & ~FACILITY_NT_BIT);
            }
            else if (HRESULT_FACILITY(hr) == FACILITY_WIN32)
            {
                status = __NTSTATUS_FROM_WIN32(HRESULT_CODE(hr));
            }
            else if (HRESULT_FACILITY(hr) == FACILITY_SSPI)
            {
                status =
                    ((NTSTATUS)(hr) <= 0 ? ((NTSTATUS)(hr))
                                         : ((NTSTATUS)(((hr) & 0x0000FFFF) | (FACILITY_SSPI << 16) | ERROR_SEVERITY_ERROR)));
            }
            else
            {
                status = WIL_STATUS_INTERNAL_ERROR;
            }
            break;
        }
        return status;
    }

    // The following set of functions all differ only based upon number of arguments.  They are unified in their handling
    // of data from each of the various error-handling types (fast fail, exceptions, etc.).
    _Post_equals_last_error_ inline DWORD GetLastErrorFail(__R_FN_PARAMS_FULL) WI_NOEXCEPT
    {
        __R_FN_UNREFERENCED;
        auto err = ::GetLastError();
        if (SUCCEEDED_WIN32(err))
        {
            // This function should only be called when GetLastError() is set to a FAILURE.
            // If you hit this assert (or are reviewing this failure telemetry), then there are one of three issues:
            //  1) Your code is using a macro (such as RETURN_IF_WIN32_BOOL_FALSE()) on a function that does not actually
            //      set the last error (consult MSDN).
            //  2) Your macro check against the error is not immediately after the API call.  Pushing it later can result
            //      in another API call between the previous one and the check resetting the last error.
            //  3) The API you're calling has a bug in it and does not accurately set the last error (there are a few
            //      examples here, such as SendMessageTimeout() that don't accurately set the last error).
            //      [MSFT internal] For these, please send mail to 'wildisc' when found and work-around with win32errorhelpers.

            WI_USAGE_ERROR_FORWARD("CALLER BUG: Macro usage error detected.  GetLastError() does not have an error.");
            return ERROR_ASSERTION_FAILURE;
        }
        return err;
    }

    inline __declspec(noinline) DWORD GetLastErrorFail() WI_NOEXCEPT
    {
        __R_FN_LOCALS_FULL_RA;
        return GetLastErrorFail(__R_FN_CALL_FULL);
    }

    _Translates_last_error_to_HRESULT_
    inline HRESULT GetLastErrorFailHr(__R_FN_PARAMS_FULL) WI_NOEXCEPT
    {
        return HRESULT_FROM_WIN32(GetLastErrorFail(__R_FN_CALL_FULL));
    }

    _Translates_last_error_to_HRESULT_
    inline __declspec(noinline) HRESULT GetLastErrorFailHr() WI_NOEXCEPT
    {
        __R_FN_LOCALS_FULL_RA;
        return GetLastErrorFailHr(__R_FN_CALL_FULL);
    }

    inline void PrintLoggingMessage(
        _Out_writes_(cchDest) _Post_z_ PWSTR pszDest,
        _Pre_satisfies_(cchDest > 0) size_t cchDest,
        _In_opt_ _Printf_format_string_ PCSTR formatString,
        _In_opt_ va_list argList) WI_NOEXCEPT
    {
        if (formatString == nullptr)
        {
            pszDest[0] = L'\0';
        }
        else if (argList == nullptr)
        {
            StringCchPrintfW(pszDest, cchDest, L"%hs", formatString);
        }
        else
        {
            wchar_t szFormatWide[2048];
            StringCchPrintfW(szFormatWide, ARRAYSIZE(szFormatWide), L"%hs", formatString);
            StringCchVPrintfW(pszDest, cchDest, szFormatWide, argList);
        }
    }

#pragma warning(push)
#pragma warning(disable : __WARNING_RETURNING_BAD_RESULT)
    // NOTE: The following two functions are unfortunate copies of strsafe.h functions that have been copied to reduce the friction associated with using
    // Result.h and ResultException.h in a build that does not have WINAPI_PARTITION_DESKTOP defined (where these are conditionally enabled).

    inline HRESULT WilStringLengthWorkerA(
        _In_reads_or_z_(cchMax) PCNZCH psz,
        _In_ _In_range_(<=, STRSAFE_MAX_CCH) size_t cchMax,
        _Out_opt_ _Deref_out_range_(<, cchMax) _Deref_out_range_(<=, _String_length_(psz)) size_t* pcchLength)
    {
        HRESULT hr = S_OK;
        size_t cchOriginalMax = cchMax;
        while (cchMax && (*psz != '\0'))
        {
            psz++;
            cchMax--;
        }
        if (cchMax == 0)
        {
            // the string is longer than cchMax
            hr = STRSAFE_E_INVALID_PARAMETER;
        }
        if (pcchLength)
        {
            if (SUCCEEDED(hr))
            {
                *pcchLength = cchOriginalMax - cchMax;
            }
            else
            {
                *pcchLength = 0;
            }
        }
        return hr;
    }

    _Must_inspect_result_
    inline HRESULT StringCchLengthA(
        _In_reads_or_z_(cchMax) PCNZCH psz,
        _In_ _In_range_(1, STRSAFE_MAX_CCH) size_t cchMax,
        _Out_opt_ _Deref_out_range_(<, cchMax) _Deref_out_range_(<=, _String_length_(psz)) size_t* pcchLength)
    {
        HRESULT hr = S_OK;
        if ((psz == nullptr) || (cchMax > STRSAFE_MAX_CCH))
        {
            hr = STRSAFE_E_INVALID_PARAMETER;
        }
        else
        {
            hr = WilStringLengthWorkerA(psz, cchMax, pcchLength);
        }
        if (FAILED(hr) && pcchLength)
        {
            *pcchLength = 0;
        }
        return hr;
    }
#pragma warning(pop)

    _Post_satisfies_(cchDest > 0 && cchDest <= cchMax) inline HRESULT
        WilStringValidateDestA(_In_reads_opt_(cchDest) PCNZCH /*pszDest*/, _In_ size_t cchDest, _In_ const size_t cchMax)
    {
        HRESULT hr = S_OK;
        if ((cchDest == 0) || (cchDest > cchMax))
        {
            hr = STRSAFE_E_INVALID_PARAMETER;
        }
        return hr;
    }

    inline HRESULT WilStringVPrintfWorkerA(
        _Out_writes_(cchDest) _Always_(_Post_z_) STRSAFE_LPSTR pszDest,
        _In_ _In_range_(1, STRSAFE_MAX_CCH) size_t cchDest,
        _Always_(_Out_opt_ _Deref_out_range_(<=, cchDest - 1)) size_t* pcchNewDestLength,
        _In_ _Printf_format_string_ STRSAFE_LPCSTR pszFormat,
        _In_ va_list argList)
    {
        HRESULT hr = S_OK;
        int iRet{};

        // leave the last space for the null terminator
        size_t cchMax = cchDest - 1;
        size_t cchNewDestLength = 0;
#undef STRSAFE_USE_SECURE_CRT
#define STRSAFE_USE_SECURE_CRT 1
#if (STRSAFE_USE_SECURE_CRT == 1) && !defined(STRSAFE_LIB_IMPL)
        iRet = _vsnprintf_s(pszDest, cchDest, cchMax, pszFormat, argList);
#else
#pragma warning(push)
#pragma warning(disable : __WARNING_BANNED_API_USAGE) // "STRSAFE not included"
        iRet = _vsnprintf(pszDest, cchMax, pszFormat, argList);
#pragma warning(pop)
#endif
        // ASSERT((iRet < 0) || (((size_t)iRet) <= cchMax));

        if ((iRet < 0) || (((size_t)iRet) > cchMax))
        {
            // need to null terminate the string
            pszDest += cchMax;
            *pszDest = '\0';

            cchNewDestLength = cchMax;

            // we have truncated pszDest
            hr = STRSAFE_E_INSUFFICIENT_BUFFER;
        }
        else if (((size_t)iRet) == cchMax)
        {
            // need to null terminate the string
            pszDest += cchMax;
            *pszDest = '\0';

            cchNewDestLength = cchMax;
        }
        else
        {
            cchNewDestLength = (size_t)iRet;
        }

        if (pcchNewDestLength)
        {
            *pcchNewDestLength = cchNewDestLength;
        }

        return hr;
    }

    inline HRESULT StringCchPrintfA(
        _Out_writes_(cchDest) _Always_(_Post_z_) STRSAFE_LPSTR pszDest,
        _In_ size_t cchDest,
        _In_ _Printf_format_string_ STRSAFE_LPCSTR pszFormat,
        ...)
    {
        HRESULT hr;
        hr = wil::details::WilStringValidateDestA(pszDest, cchDest, STRSAFE_MAX_CCH);
        if (SUCCEEDED(hr))
        {
            va_list argList;
            va_start(argList, pszFormat);
            hr = wil::details::WilStringVPrintfWorkerA(pszDest, cchDest, nullptr, pszFormat, argList);
            va_end(argList);
        }
        else if (cchDest > 0)
        {
            *pszDest = '\0';
        }
        return hr;
    }

    _Ret_range_(sizeof(char), (psz == nullptr) ? sizeof(char) : (_String_length_(psz) + sizeof(char)))
    inline size_t ResultStringSize(_In_opt_ PCSTR psz)
    {
        return (psz == nullptr) ? sizeof(char) : (strlen(psz) + sizeof(char));
    }

    _Ret_range_(sizeof(wchar_t), (psz == nullptr) ? sizeof(wchar_t) : ((_String_length_(psz) + 1) * sizeof(wchar_t)))
    inline size_t ResultStringSize(_In_opt_ PCWSTR psz)
    {
        return (psz == nullptr) ? sizeof(wchar_t) : (wcslen(psz) + 1) * sizeof(wchar_t);
    }

    template <typename TString>
    _Ret_range_(pStart, pEnd)
    inline unsigned char* WriteResultString(
        _Pre_satisfies_(pStart <= pEnd) _When_((pStart == pEnd) || (pszString == nullptr) || (pszString[0] == 0), _In_opt_) _When_(
            (pStart != pEnd) && (pszString != nullptr) && (pszString[0] != 0),
            _Out_writes_bytes_opt_(_String_length_(pszString) * sizeof(pszString[0]))) unsigned char* pStart,
        _Pre_satisfies_(pEnd >= pStart) unsigned char* pEnd, // NOLINT(readability-non-const-parameter): For consistency with pStart
        _In_opt_z_ TString pszString,
        _Outptr_result_maybenull_z_ TString* ppszBufferString)
    {
        // No space? Null string? Do nothing.
        if ((pStart == pEnd) || !pszString || !*pszString)
        {
            assign_null_to_opt_param(ppszBufferString);
            return pStart;
        }

        // Treats the range pStart--pEnd as a memory buffer into which pszString is copied. A pointer to
        // the start of the copied string is placed into ppszStringBuffer. If the buffer isn't big enough,
        // do nothing, and tell the caller nothing was written.
        size_t const stringSize = ResultStringSize(pszString);
        size_t const bufferSize = pEnd - pStart;
        if (bufferSize < stringSize)
        {
            assign_null_to_opt_param(ppszBufferString);
            return pStart;
        }

        memcpy_s(pStart, bufferSize, pszString, stringSize);
        assign_to_opt_param(
            ppszBufferString,
            reinterpret_cast<TString>(
                pStart)); // lgtm[cpp/incorrect-string-type-conversion] False positive - The query is misinterpreting a buffer (char *) with a MBS string, the cast to TString is expected.
        return pStart + stringSize;
    }

    _Ret_range_(0, (cchMax > 0) ? cchMax - 1 : 0)
    inline size_t UntrustedStringLength(_In_ PCSTR psz, _In_ size_t cchMax)
    {
        size_t cbLength;
        return SUCCEEDED(wil::details::StringCchLengthA(psz, cchMax, &cbLength)) ? cbLength : 0;
    }
    _Ret_range_(0, (cchMax > 0) ? cchMax - 1 : 0)
    inline size_t UntrustedStringLength(_In_ PCWSTR psz, _In_ size_t cchMax)
    {
        size_t cbLength;
        return SUCCEEDED(::StringCchLengthW(psz, cchMax, &cbLength)) ? cbLength : 0;
    }

    template <typename TString>
    _Ret_range_(pStart, pEnd)
    inline unsigned char* GetResultString(
        _In_reads_to_ptr_opt_(pEnd) unsigned char* pStart, _Pre_satisfies_(pEnd >= pStart) unsigned char* pEnd, _Out_ TString* ppszBufferString)
    {
        size_t cchLen = UntrustedStringLength(reinterpret_cast<TString>(pStart), (pEnd - pStart) / sizeof((*ppszBufferString)[0]));
        *ppszBufferString = (cchLen > 0) ? reinterpret_cast<TString>(pStart) : nullptr;
        auto pReturn = (wistd::min)(pEnd, pStart + ((cchLen + 1) * sizeof((*ppszBufferString)[0])));
        __analysis_assume((pReturn >= pStart) && (pReturn <= pEnd));
        return pReturn;
    }
} // namespace details
/// @endcond

//*****************************************************************************
// WIL result handling initializers
//
// Generally, callers do not need to manually initialize WIL. This header creates
// the appropriate .CRT init section pieces through global objects to ensure that
// WilInitialize... is called before DllMain or main().
//
// Certain binaries do not link with the CRT or do not support .CRT-section based
// initializers. Those binaries must link only with other static libraries that
// also set RESULT_SUPPRESS_STATIC_INITIALIZERS to ensure no .CRT inits are left,
// and they should call one of the WilInitialize_ResultMacros_??? methods during
// their initialization phase.  Skipping this initialization path is OK as well,
// but results in a slightly degraded experience with result reporting.
//
// Calling WilInitialize_ResultMacros_DesktopOrSystem_SuppressPrivateApiUse provides:
// - The name of the current module in wil::FailureInfo::pszModule
// - The name of the returning-to module during wil/staging.h failures
//*****************************************************************************

#if WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP | WINAPI_PARTITION_SYSTEM)
//! Call this method to initialize WIL manually in a module where RESULT_SUPPRESS_STATIC_INITIALIZERS is required. WIL will
//! only use publicly documented APIs.
inline void WilInitialize_ResultMacros_DesktopOrSystem_SuppressPrivateApiUse()
{
    details::g_pfnGetModuleName = details::GetCurrentModuleName;
    details::g_pfnGetModuleInformation = details::GetModuleInformation;
    details::g_pfnDebugBreak = details::DebugBreak;
    details::g_pfnRaiseFailFastException = wil::details::WilDynamicLoadRaiseFailFastException;
}

/// @cond
namespace details
{
#ifndef RESULT_SUPPRESS_STATIC_INITIALIZERS
#if !defined(BUILD_WINDOWS) || defined(WIL_SUPPRESS_PRIVATE_API_USE)
    WI_HEADER_INITIALIZATION_FUNCTION(WilInitialize_ResultMacros_DesktopOrSystem_SuppressPrivateApiUse, [] {
        ::wil::WilInitialize_ResultMacros_DesktopOrSystem_SuppressPrivateApiUse();
        return 1;
    });
#endif
#endif
} // namespace details
/// @endcond
#else  // !WINAPI_PARTITION_DESKTOP, !WINAPI_PARTITION_SYSTEM, explicitly assume these modules can direct link
namespace details
{
    WI_HEADER_INITIALIZATION_FUNCTION(WilInitialize_ResultMacros_AppOnly, [] {
        g_pfnRaiseFailFastException = ::RaiseFailFastException;
        return 1;
    });
} // namespace details
#endif // WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP | WINAPI_PARTITION_SYSTEM)

//*****************************************************************************
// Public Error Handling Helpers
//*****************************************************************************

//! Call this method to determine if process shutdown is in progress (allows avoiding work during dll unload).
inline bool ProcessShutdownInProgress()
{
    return (details::g_processShutdownInProgress || (details::g_pfnDllShutdownInProgress ? details::g_pfnDllShutdownInProgress() : false));
}

/** Use this object to wrap an object that wants to prevent its destructor from being run when the process is shutting down,
but the hosting DLL doesn't support CRT initializers (such as kernelbase.dll).  The hosting DLL is responsible for calling
Construct() and Destroy() to manually run the constructor and destructor during DLL load & unload.
Upon process shutdown a method (ProcessShutdown()) is called that must be implemented on the object, otherwise the destructor is
called as is typical. */
template <class T>
class manually_managed_shutdown_aware_object
{
public:
    manually_managed_shutdown_aware_object() = default;
    manually_managed_shutdown_aware_object(manually_managed_shutdown_aware_object const&) = delete;
    void operator=(manually_managed_shutdown_aware_object const&) = delete;

    void construct()
    {
        void* var = &m_raw;
        ::new (var) T();
    }

    void destroy()
    {
        if (ProcessShutdownInProgress())
        {
            get().ProcessShutdown();
        }
        else
        {
            (&get())->~T();
        }
    }

    //! Retrieves a reference to the contained object
    T& get() WI_NOEXCEPT
    {
        return *reinterpret_cast<T*>(&m_raw);
    }

private:
    alignas(T) unsigned char m_raw[sizeof(T)];
};

/** Use this object to wrap an object that wants to prevent its destructor from being run when the process is shutting down.
Upon process shutdown a method (ProcessShutdown()) is called that must be implemented on the object, otherwise the destructor is
called as is typical. */
template <class T>
class shutdown_aware_object
{
public:
    shutdown_aware_object()
    {
        m_object.construct();
    }

    ~shutdown_aware_object()
    {
        m_object.destroy();
    }

    shutdown_aware_object(shutdown_aware_object const&) = delete;
    void operator=(shutdown_aware_object const&) = delete;

    //! Retrieves a reference to the contained object
    T& get() WI_NOEXCEPT
    {
        return m_object.get();
    }

private:
    manually_managed_shutdown_aware_object<T> m_object;
};

/** Use this object to wrap an object that wants to prevent its destructor from being run when the process is shutting down. */
template <class T>
class object_without_destructor_on_shutdown
{
public:
    object_without_destructor_on_shutdown()
    {
        void* var = &m_raw;
        ::new (var) T();
    }

    ~object_without_destructor_on_shutdown()
    {
        if (!ProcessShutdownInProgress())
        {
            get().~T();
        }
    }

    object_without_destructor_on_shutdown(object_without_destructor_on_shutdown const&) = delete;
    void operator=(object_without_destructor_on_shutdown const&) = delete;

    //! Retrieves a reference to the contained object
    T& get() WI_NOEXCEPT
    {
        return *reinterpret_cast<T*>(&m_raw);
    }

private:
    alignas(T) unsigned char m_raw[sizeof(T)]{};
};

/** Forward your DLLMain to this function so that WIL can have visibility into whether a DLL unload is because
of termination or normal unload.  Note that when g_pfnDllShutdownInProgress is set, WIL attempts to make this
determination on its own without this callback.  Suppressing private APIs requires use of this. */
inline void DLLMain(HINSTANCE, DWORD reason, _In_opt_ LPVOID reserved)
{
    if (!details::g_processShutdownInProgress)
    {
        if ((reason == DLL_PROCESS_DETACH) && (reserved != nullptr))
        {
            details::g_processShutdownInProgress = true;
        }
    }
}

// [optionally] Plug in fallback telemetry reporting
// Normally, the callback is owned by including ResultLogging.h in the including module.  Alternatively a module
// could re-route fallback telemetry to any ONE specific provider by calling this method.
inline void SetResultTelemetryFallback(_In_opt_ decltype(details::g_pfnTelemetryCallback) callbackFunction)
{
    // Only ONE telemetry provider can own the fallback telemetry callback.
    __FAIL_FAST_IMMEDIATE_ASSERT__(
        (details::g_pfnTelemetryCallback == nullptr) || (callbackFunction == nullptr) ||
        (details::g_pfnTelemetryCallback == callbackFunction));
    details::g_pfnTelemetryCallback = callbackFunction;
}

// [optionally] Plug in result logging (do not use for telemetry)
// This provides the ability for a module to hook all failures flowing through the system for inspection
// and/or logging.
inline void SetResultLoggingCallback(_In_opt_ decltype(details::g_pfnLoggingCallback) callbackFunction)
{
    // Only ONE function can own the result logging callback
    __FAIL_FAST_IMMEDIATE_ASSERT__(
        (details::g_pfnLoggingCallback == nullptr) || (callbackFunction == nullptr) ||
        (details::g_pfnLoggingCallback == callbackFunction));
    details::g_pfnLoggingCallback = callbackFunction;
}

// [optionally] Plug in custom result messages
// There are some purposes that require translating the full information that is known about a failure
// into a message to be logged (either through the console for debugging OR as the message attached
// to a Platform::Exception^).  This callback allows a module to format the string itself away from the
// default.
inline void SetResultMessageCallback(_In_opt_ decltype(wil::g_pfnResultLoggingCallback) callbackFunction)
{
    // Only ONE function can own the result message callback
    __FAIL_FAST_IMMEDIATE_ASSERT__(
        (g_pfnResultLoggingCallback == nullptr) || (callbackFunction == nullptr) || (g_pfnResultLoggingCallback == callbackFunction));
    details::g_resultMessageCallbackSet = true;
    g_pfnResultLoggingCallback = callbackFunction;
}

// [optionally] Plug in exception remapping
// A module can plug a callback in using this function to setup custom exception handling to allow any
// exception type to be converted into an HRESULT from exception barriers.
inline void SetResultFromCaughtExceptionCallback(_In_opt_ decltype(wil::g_pfnResultFromCaughtException) callbackFunction)
{
    // Only ONE function can own the exception conversion
    __FAIL_FAST_IMMEDIATE_ASSERT__(
        (g_pfnResultFromCaughtException == nullptr) || (callbackFunction == nullptr) ||
        (g_pfnResultFromCaughtException == callbackFunction));
    g_pfnResultFromCaughtException = callbackFunction;
}

// [optionally] Plug in exception remapping
// This provides the ability for a module to call RoOriginateError in case of a failure.
// Normally, the callback is owned by including result_originate.h in the including module.  Alternatively a module
// could re-route error origination callback to its own implementation.
inline void SetOriginateErrorCallback(_In_opt_ decltype(details::g_pfnOriginateCallback) callbackFunction)
{
    // Only ONE function can own the error origination callback
    __FAIL_FAST_IMMEDIATE_ASSERT__(
        (details::g_pfnOriginateCallback == nullptr) || (callbackFunction == nullptr) ||
        (details::g_pfnOriginateCallback == callbackFunction));
    details::g_pfnOriginateCallback = callbackFunction;
}

// [optionally] Plug in failfast callback
// This provides the ability for a module to call RoFailFastWithErrorContext in the failfast handler -if- there is stowed
// exception data available.  Normally, the callback is owned by including result_originate.h in the including module.
// Alternatively a module could re-route to its own implementation.
inline void SetFailfastWithContextCallback(_In_opt_ decltype(details::g_pfnFailfastWithContextCallback) callbackFunction)
{
    // Only ONE function can own the failfast with context callback
    __FAIL_FAST_IMMEDIATE_ASSERT__(
        (details::g_pfnFailfastWithContextCallback == nullptr) || (callbackFunction == nullptr) ||
        (details::g_pfnFailfastWithContextCallback == callbackFunction));
    details::g_pfnFailfastWithContextCallback = callbackFunction;
}

// A RAII wrapper around the storage of a FailureInfo struct (which is normally meant to be consumed
// on the stack or from the caller).  The storage of FailureInfo needs to copy some data internally
// for lifetime purposes.

class StoredFailureInfo
{
public:
    StoredFailureInfo() WI_NOEXCEPT
    {
        ::ZeroMemory(&m_failureInfo, sizeof(m_failureInfo));
    }

    StoredFailureInfo(FailureInfo const& other) WI_NOEXCEPT
    {
        SetFailureInfo(other);
    }

    WI_NODISCARD FailureInfo const& GetFailureInfo() const WI_NOEXCEPT
    {
        return m_failureInfo;
    }

    void SetFailureInfo(FailureInfo const& failure) WI_NOEXCEPT
    {
        m_failureInfo = failure;

        size_t const cbNeed = details::ResultStringSize(failure.pszMessage) + details::ResultStringSize(failure.pszCode) +
                              details::ResultStringSize(failure.pszFunction) + details::ResultStringSize(failure.pszFile) +
                              details::ResultStringSize(failure.pszCallContext) + details::ResultStringSize(failure.pszModule) +
                              details::ResultStringSize(failure.callContextCurrent.contextName) +
                              details::ResultStringSize(failure.callContextCurrent.contextMessage) +
                              details::ResultStringSize(failure.callContextOriginating.contextName) +
                              details::ResultStringSize(failure.callContextOriginating.contextMessage);

        if (!m_spStrings.unique() || (m_spStrings.size() < cbNeed))
        {
            m_spStrings.reset();
            m_spStrings.create(cbNeed);
        }

        size_t cbAlloc;
        unsigned char* pBuffer = static_cast<unsigned char*>(m_spStrings.get(&cbAlloc));
        unsigned char* pBufferEnd = (pBuffer != nullptr) ? pBuffer + cbAlloc : nullptr;

        if (pBuffer)
        {
            pBuffer = details::WriteResultString(pBuffer, pBufferEnd, failure.pszMessage, &m_failureInfo.pszMessage);
            pBuffer = details::WriteResultString(pBuffer, pBufferEnd, failure.pszCode, &m_failureInfo.pszCode);
            pBuffer = details::WriteResultString(pBuffer, pBufferEnd, failure.pszFunction, &m_failureInfo.pszFunction);
            pBuffer = details::WriteResultString(pBuffer, pBufferEnd, failure.pszFile, &m_failureInfo.pszFile);
            pBuffer = details::WriteResultString(pBuffer, pBufferEnd, failure.pszCallContext, &m_failureInfo.pszCallContext);
            pBuffer = details::WriteResultString(pBuffer, pBufferEnd, failure.pszModule, &m_failureInfo.pszModule);
            pBuffer = details::WriteResultString(
                pBuffer, pBufferEnd, failure.callContextCurrent.contextName, &m_failureInfo.callContextCurrent.contextName);
            pBuffer = details::WriteResultString(
                pBuffer, pBufferEnd, failure.callContextCurrent.contextMessage, &m_failureInfo.callContextCurrent.contextMessage);
            pBuffer = details::WriteResultString(
                pBuffer, pBufferEnd, failure.callContextOriginating.contextName, &m_failureInfo.callContextOriginating.contextName);
            pBuffer = details::WriteResultString(
                pBuffer, pBufferEnd, failure.callContextOriginating.contextMessage, &m_failureInfo.callContextOriginating.contextMessage);
            ZeroMemory(pBuffer, pBufferEnd - pBuffer);
        }
    }

    // Relies upon generated copy constructor and assignment operator

private:
    FailureInfo m_failureInfo;
    details::shared_buffer m_spStrings;
};

#if defined(WIL_ENABLE_EXCEPTIONS) || defined(WIL_FORCE_INCLUDE_RESULT_EXCEPTION)

//! This is WIL's default exception class thrown from all THROW_XXX macros (outside of c++/cx).
//! This class stores all of the FailureInfo context that is available when the exception is thrown.  It's also caught by
//! exception guards for automatic conversion to HRESULT.
//!
//! In c++/cx, Platform::Exception^ is used instead of this class (unless @ref wil::g_fResultThrowPlatformException has been
//! changed).
class ResultException : public std::exception
{
public:
    //! Constructs a new ResultException from an existing FailureInfo.
    ResultException(const FailureInfo& failure) WI_NOEXCEPT : m_failure(failure)
    {
    }

    //! Constructs a new exception type from a given HRESULT (use only for constructing custom exception types).
    ResultException(_Pre_satisfies_(hr < 0) HRESULT hr) WI_NOEXCEPT : m_failure(CustomExceptionFailureInfo(hr))
    {
    }

    //! Returns the failed HRESULT that this exception represents.
    WI_NODISCARD _Always_(_Post_satisfies_(return < 0)) HRESULT GetErrorCode() const WI_NOEXCEPT
    {
        HRESULT const hr = m_failure.GetFailureInfo().hr;
        __analysis_assume(hr < 0);
        return hr;
    }

    //! Returns the failed NTSTATUS that this exception represents.
    WI_NODISCARD _Always_(_Post_satisfies_(return < 0)) NTSTATUS GetStatusCode() const WI_NOEXCEPT
    {
        NTSTATUS const status = m_failure.GetFailureInfo().status;
        __analysis_assume(status < 0);
        return status;
    }

    //! Get a reference to the stored FailureInfo.
    WI_NODISCARD FailureInfo const& GetFailureInfo() const WI_NOEXCEPT
    {
        return m_failure.GetFailureInfo();
    }

    //! Sets the stored FailureInfo (use primarily only when constructing custom exception types).
    void SetFailureInfo(FailureInfo const& failure) WI_NOEXCEPT
    {
        m_failure.SetFailureInfo(failure);
    }

    //! Provides a string representing the FailureInfo from this exception.
    WI_NODISCARD const char* __CLR_OR_THIS_CALL what() const WI_NOEXCEPT override
    {
#if !defined(NONLS) && !defined(NOAPISET)
        if (!m_what)
        {
            wchar_t message[2048];
            GetFailureLogString(message, ARRAYSIZE(message), m_failure.GetFailureInfo());

            int len = WideCharToMultiByte(CP_ACP, 0, message, -1, nullptr, 0, nullptr, nullptr);
            if (!m_what.create(len))
            {
                // Allocation failed, return placeholder string.
                return "WIL Exception";
            }

            WideCharToMultiByte(CP_ACP, 0, message, -1, static_cast<char*>(m_what.get()), len, nullptr, nullptr);
        }
        return static_cast<const char*>(m_what.get());
#else
        if (!m_what)
        {
            wchar_t message[2048];
            GetFailureLogString(message, ARRAYSIZE(message), m_failure.GetFailureInfo());

            char messageA[1024];
            wil::details::StringCchPrintfA(messageA, ARRAYSIZE(messageA), "%ws", message);
            m_what.create(messageA, strlen(messageA) + sizeof(*messageA));
        }
        return static_cast<const char*>(m_what.get());
#endif
    }

    // Relies upon auto-generated copy constructor and assignment operator
protected:
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes): Historically part of API and too risky to change
    StoredFailureInfo m_failure;           //!< The failure information for this exception
    mutable details::shared_buffer m_what; //!< The on-demand generated what() string
    // NOLINTEND(misc-non-private-member-variables-in-classes)

    //! Use to produce a custom FailureInfo from an HRESULT (use only when constructing custom exception types).
    static FailureInfo CustomExceptionFailureInfo(HRESULT hr) WI_NOEXCEPT
    {
        FailureInfo info = {};
        info.type = FailureType::Exception;
        info.hr = hr;
        return info;
    }
};
#endif

//*****************************************************************************
// Public Helpers that catch -- mostly only enabled when exceptions are enabled
//*****************************************************************************

// ResultFromCaughtException is a function that is meant to be called from within a catch(...) block.  Internally
// it re-throws and catches the exception to convert it to an HRESULT.  If an exception is of an unrecognized type
// the function will fail fast.
//
// try
// {
//     // Code
// }
// catch (...)
// {
//     hr = wil::ResultFromCaughtException();
// }
_Always_(_Post_satisfies_(return < 0)) __declspec(noinline) inline HRESULT ResultFromCaughtException() WI_NOEXCEPT
{
    bool isNormalized = false;
    HRESULT hr = S_OK;
    if (details::g_pfnResultFromCaughtExceptionInternal)
    {
        hr = details::g_pfnResultFromCaughtExceptionInternal(nullptr, 0, &isNormalized).hr;
    }
    if (FAILED(hr))
    {
        return hr;
    }

    // Caller bug: an unknown exception was thrown
    __WIL_PRIVATE_FAIL_FAST_HR_IF(__HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION), g_fResultFailFastUnknownExceptions);
    return __HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION);
}

//! Identical to 'throw;', but can be called from error-code neutral code to rethrow in code that *may* be running under an
//! exception context
inline void RethrowCaughtException()
{
    // We always want to rethrow the exception under normal circumstances.  Ordinarily, we could actually guarantee
    // this as we should be able to rethrow if we caught an exception, but if we got here in the middle of running
    // dynamic initializers, then it's possible that we haven't yet setup the rethrow function pointer, thus the
    // runtime check without the noreturn annotation.

    if (details::g_pfnRethrow)
    {
        details::g_pfnRethrow();
    }
}

//! Identical to 'throw ResultException(failure);', but can be referenced from error-code neutral code
inline void ThrowResultException(const FailureInfo& failure)
{
    if (details::g_pfnThrowResultException)
    {
        details::g_pfnThrowResultException(failure);
    }
}

/// @cond
namespace details
{
#ifdef WIL_ENABLE_EXCEPTIONS
    //*****************************************************************************
    // Private helpers to catch and propagate exceptions
    //*****************************************************************************

    RESULT_NORETURN inline void TerminateAndReportError(_In_opt_ PEXCEPTION_POINTERS)
    {
        // This is an intentional fail-fast that was caught by an exception guard with WIL.  Look back up the callstack to
        // determine the source of the actual exception being thrown.  The exception guard used by the calling code did not expect
        // this exception type to be thrown or is specifically requesting fail-fast for this class of exception.

        FailureInfo failure{};
        WilFailFast(failure);
    }

    inline void MaybeGetExceptionString(
        const ResultException& exception,
        _Out_writes_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars)
    {
        if (debugString)
        {
            GetFailureLogString(debugString, debugStringChars, exception.GetFailureInfo());
        }
    }

    inline void MaybeGetExceptionString(
        const std::exception& exception,
        _Out_writes_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars)
    {
        if (debugString)
        {
            StringCchPrintfW(debugString, debugStringChars, L"std::exception: %hs", exception.what());
        }
    }

    inline HRESULT ResultFromKnownException(const ResultException& exception, const DiagnosticsInfo& diagnostics, void* returnAddress)
    {
        wchar_t message[2048]{};
        MaybeGetExceptionString(exception, message, ARRAYSIZE(message));
        auto hr = exception.GetErrorCode();
        wil::details::ReportFailure_Base<FailureType::Log>(
            __R_DIAGNOSTICS_RA(diagnostics, returnAddress), ResultStatus::FromResult(hr), message);
        return hr;
    }

    inline HRESULT ResultFromKnownException(const std::bad_alloc& exception, const DiagnosticsInfo& diagnostics, void* returnAddress)
    {
        wchar_t message[2048]{};
        MaybeGetExceptionString(exception, message, ARRAYSIZE(message));
        constexpr auto hr = E_OUTOFMEMORY;
        wil::details::ReportFailure_Base<FailureType::Log>(
            __R_DIAGNOSTICS_RA(diagnostics, returnAddress), ResultStatus::FromResult(hr), message);
        return hr;
    }

    inline HRESULT ResultFromKnownException(const std::exception& exception, const DiagnosticsInfo& diagnostics, void* returnAddress)
    {
        wchar_t message[2048]{};
        MaybeGetExceptionString(exception, message, ARRAYSIZE(message));
        constexpr auto hr = __HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION);
        ReportFailure_Base<FailureType::Log>(__R_DIAGNOSTICS_RA(diagnostics, returnAddress), ResultStatus::FromResult(hr), message);
        return hr;
    }

    inline HRESULT ResultFromKnownException_CppWinRT(const DiagnosticsInfo& diagnostics, void* returnAddress)
    {
        if (g_pfnResultFromCaughtException_CppWinRt)
        {
            wchar_t message[2048]{};
            bool ignored;
            auto hr = g_pfnResultFromCaughtException_CppWinRt(message, ARRAYSIZE(message), &ignored);
            if (FAILED(hr))
            {
                ReportFailure_Base<FailureType::Log>(__R_DIAGNOSTICS_RA(diagnostics, returnAddress), ResultStatus::FromResult(hr), message);
                return hr;
            }
        }

        // Indicate that this either isn't a C++/WinRT exception or a handler isn't configured by returning success
        return S_OK;
    }

    inline HRESULT RecognizeCaughtExceptionFromCallback(
        _Inout_updates_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars)
    {
        HRESULT hr = g_pfnResultFromCaughtException();

        // If we still don't know the error -- or we would like to get the debug string for the error (if possible) we
        // rethrow and catch std::exception.

        if (SUCCEEDED(hr) || debugString)
        {
            try
            {
                throw;
            }
            catch (std::exception& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                if (SUCCEEDED(hr))
                {
                    hr = __HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION);
                }
            }
            catch (...)
            {
                // Fall through to returning 'hr' below
            }
        }

        return hr;
    }

    // clang-format off
#ifdef __cplusplus_winrt
    inline Platform::String^ GetPlatformExceptionMessage(Platform::Exception^ exception)
    {
        struct RawExceptionData_Partial
        {
            PCWSTR description;
            PCWSTR restrictedErrorString;
        };

        auto exceptionPtr = reinterpret_cast<void*>(static_cast<::Platform::Object^>(exception));
        auto exceptionInfoPtr = reinterpret_cast<ULONG_PTR*>(exceptionPtr) - 1;
        auto partial = reinterpret_cast<RawExceptionData_Partial*>(*exceptionInfoPtr);

        Platform::String^ message = exception->Message;

        PCWSTR errorString = partial->restrictedErrorString;
        PCWSTR messageString = reinterpret_cast<PCWSTR>(message ? message->Data() : nullptr);

        // An old Platform::Exception^ bug that did not actually expose the error string out of the exception
        // message.  We do it by hand here if the message associated with the strong does not contain the
        // message that was originally attached to the string (in the fixed version it will).

        if ((errorString && *errorString && messageString) && (wcsstr(messageString, errorString) == nullptr))
        {
            return ref new Platform::String(reinterpret_cast<_Null_terminated_ const __wchar_t*>(errorString));
        }
        return message;
    }

    inline void MaybeGetExceptionString(
        _In_ Platform::Exception^ exception,
        _Out_writes_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars)
    {
        if (debugString)
        {
            auto message = GetPlatformExceptionMessage(exception);
            auto messageString = !message ? L"(null Message)" : reinterpret_cast<PCWSTR>(message->Data());
            StringCchPrintfW(debugString, debugStringChars, L"Platform::Exception^: %ws", messageString);
        }
    }

    inline HRESULT ResultFromKnownException(
        Platform::Exception^ exception, const DiagnosticsInfo& diagnostics, void* returnAddress)
    {
        wchar_t message[2048];
        message[0] = L'\0';
        MaybeGetExceptionString(exception, message, ARRAYSIZE(message));
        auto hr = exception->HResult;
        wil::details::ReportFailure_Base<FailureType::Log>(
            __R_DIAGNOSTICS_RA(diagnostics, returnAddress), ResultStatus::FromResult(hr), message);
        return hr;
    }

    inline HRESULT __stdcall ResultFromCaughtException_WinRt(
        _Inout_updates_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars,
        _Inout_ bool* isNormalized) WI_NOEXCEPT
    {
        if (g_pfnResultFromCaughtException)
        {
            try
            {
                throw;
            }
            catch (const ResultException& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return exception.GetErrorCode();
            }
            catch (Platform::Exception^ exception)
            {
                *isNormalized = true;
                // We need to call __abi_translateCurrentException so that the CX runtime will pull the originated error
                // information out of the exception object and place it back into thread-local storage.
                __abi_translateCurrentException(false);
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return exception->HResult;
            }
            catch (const std::bad_alloc& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return E_OUTOFMEMORY;
            }
            catch (...)
            {
                auto hr = RecognizeCaughtExceptionFromCallback(debugString, debugStringChars);
                if (FAILED(hr))
                {
                    return hr;
                }
            }
        }
        else
        {
            try
            {
                throw;
            }
            catch (const ResultException& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return exception.GetErrorCode();
            }
            catch (Platform::Exception^ exception)
            {
                *isNormalized = true;
                // We need to call __abi_translateCurrentException so that the CX runtime will pull the originated error
                // information out of the exception object and place it back into thread-local storage.
                __abi_translateCurrentException(false);
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return exception->HResult;
            }
            catch (const std::bad_alloc& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return E_OUTOFMEMORY;
            }
            catch (std::exception& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION);
            }
            catch (...)
            {
                // Fall through to returning 'S_OK' below
            }
        }

        // Tell the caller that we were unable to map the exception by succeeding...
        return S_OK;
    }

    // WinRT supporting version to execute a functor and catch known exceptions.
    inline HRESULT __stdcall ResultFromKnownExceptions_WinRt(
        const DiagnosticsInfo& diagnostics, void* returnAddress, SupportedExceptions supported, IFunctor& functor)
    {
        WI_ASSERT(supported != SupportedExceptions::Default);

        switch (supported)
        {
        case SupportedExceptions::Known:
            try
            {
                return functor.Run();
            }
            catch (const ResultException& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (Platform::Exception^ exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (const std::bad_alloc& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (std::exception& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (...)
            {
                auto hr = ResultFromKnownException_CppWinRT(diagnostics, returnAddress);
                if (FAILED(hr))
                {
                    return hr;
                }

                // Unknown exception
                throw;
            }
            break;

        case SupportedExceptions::ThrownOrAlloc:
            try
            {
                return functor.Run();
            }
            catch (const ResultException& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (Platform::Exception^ exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (const std::bad_alloc& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            break;

        case SupportedExceptions::Thrown:
            try
            {
                return functor.Run();
            }
            catch (const ResultException& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (Platform::Exception^ exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            break;
        }

        WI_ASSERT(false);
        return S_OK;
    }

    inline void __stdcall ThrowPlatformException(FailureInfo const& failure, LPCWSTR debugString)
    {
        throw Platform::Exception::CreateException(
            failure.hr, ref new Platform::String(reinterpret_cast<_Null_terminated_ const __wchar_t*>(debugString)));
    }

#if !defined(RESULT_SUPPRESS_STATIC_INITIALIZERS)
    WI_HEADER_INITIALIZATION_FUNCTION(InitializeWinRt, [] {
        g_pfnResultFromCaughtException_WinRt = ResultFromCaughtException_WinRt;
        g_pfnResultFromKnownExceptions_WinRt = ResultFromKnownExceptions_WinRt;
        g_pfnThrowPlatformException = ThrowPlatformException;
        return 1;
    });
#endif
#endif
    // clang-format on

    inline void __stdcall Rethrow()
    {
        throw;
    }

    inline void __stdcall ThrowResultExceptionInternal(const FailureInfo& failure)
    {
        throw ResultException(failure);
    }

    __declspec(noinline) inline ResultStatus __stdcall ResultFromCaughtExceptionInternal(
        _Out_writes_opt_(debugStringChars) PWSTR debugString,
        _When_(debugString != nullptr, _Pre_satisfies_(debugStringChars > 0)) size_t debugStringChars,
        _Out_ bool* isNormalized) WI_NOEXCEPT
    {
        if (debugString)
        {
            *debugString = L'\0';
        }
        *isNormalized = false;

        if (details::g_pfnResultFromCaughtException_CppWinRt != nullptr)
        {
            const auto hr = details::g_pfnResultFromCaughtException_CppWinRt(debugString, debugStringChars, isNormalized);
            if (FAILED(hr))
            {
                return ResultStatus::FromResult(hr);
            }
        }

        if (details::g_pfnResultFromCaughtException_WinRt != nullptr)
        {
            const auto hr = details::g_pfnResultFromCaughtException_WinRt(debugString, debugStringChars, isNormalized);
            return ResultStatus::FromResult(hr);
        }

        if (g_pfnResultFromCaughtException)
        {
            try
            {
                throw;
            }
            catch (const ResultException& exception)
            {
                *isNormalized = true;
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return ResultStatus::FromFailureInfo(exception.GetFailureInfo());
            }
            catch (const std::bad_alloc& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return ResultStatus::FromResult(E_OUTOFMEMORY);
            }
            catch (...)
            {
                auto hr = RecognizeCaughtExceptionFromCallback(debugString, debugStringChars);
                if (FAILED(hr))
                {
                    return ResultStatus::FromResult(hr);
                }
            }
        }
        else
        {
            try
            {
                throw;
            }
            catch (const ResultException& exception)
            {
                *isNormalized = true;
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return ResultStatus::FromFailureInfo(exception.GetFailureInfo());
            }
            catch (const std::bad_alloc& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return ResultStatus::FromResult(E_OUTOFMEMORY);
            }
            catch (std::exception& exception)
            {
                MaybeGetExceptionString(exception, debugString, debugStringChars);
                return ResultStatus::FromResult(__HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION));
            }
            catch (...)
            {
                // Fall through to returning 'S_OK' below
            }
        }

        // Tell the caller that we were unable to map the exception by succeeding...
        return ResultStatus::FromResult(S_OK);
    }

    // Runs the given functor, converting any exceptions of the supported types that are known to HRESULTs and returning
    // that HRESULT.  Does NOT attempt to catch unknown exceptions (which propagate).  Primarily used by SEH exception
    // handling techniques to stop at the point the exception is thrown.
    inline HRESULT ResultFromKnownExceptions(const DiagnosticsInfo& diagnostics, void* returnAddress, SupportedExceptions supported, IFunctor& functor)
    {
        if (supported == SupportedExceptions::Default)
        {
            supported = g_fResultSupportStdException ? SupportedExceptions::Known : SupportedExceptions::ThrownOrAlloc;
        }

        if ((details::g_pfnResultFromKnownExceptions_WinRt != nullptr) &&
            ((supported == SupportedExceptions::Known) || (supported == SupportedExceptions::Thrown) ||
             (supported == SupportedExceptions::ThrownOrAlloc)))
        {
            return details::g_pfnResultFromKnownExceptions_WinRt(diagnostics, returnAddress, supported, functor);
        }

        switch (supported)
        {
        case SupportedExceptions::Known:
            try
            {
                return functor.Run();
            }
            catch (const ResultException& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (const std::bad_alloc& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (std::exception& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (...)
            {
                auto hr = ResultFromKnownException_CppWinRT(diagnostics, returnAddress);
                if (FAILED(hr))
                {
                    return hr;
                }

                // Unknown exception
                throw;
            }

        case SupportedExceptions::ThrownOrAlloc:
            try
            {
                return functor.Run();
            }
            catch (const ResultException& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }
            catch (const std::bad_alloc& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }

        case SupportedExceptions::Thrown:
            try
            {
                return functor.Run();
            }
            catch (const ResultException& exception)
            {
                return ResultFromKnownException(exception, diagnostics, returnAddress);
            }

        case SupportedExceptions::All:
            try
            {
                return functor.Run();
            }
            catch (...)
            {
                return wil::details::ReportFailure_CaughtException<FailureType::Log>(
                    __R_DIAGNOSTICS_RA(diagnostics, returnAddress), supported);
            }

        case SupportedExceptions::None:
            return functor.Run();

        case SupportedExceptions::Default:
            WI_ASSERT(false);
        }

        WI_ASSERT(false);
        return S_OK;
    }

    inline HRESULT ResultFromExceptionSeh(
        const DiagnosticsInfo& diagnostics, void* returnAddress, SupportedExceptions supported, IFunctor& functor) WI_NOEXCEPT
    {
#if defined(_MSC_VER)
        __try
#endif
        {
            return wil::details::ResultFromKnownExceptions(diagnostics, returnAddress, supported, functor);
        }
#if defined(_MSC_VER)
        __except (wil::details::TerminateAndReportError(GetExceptionInformation()), EXCEPTION_CONTINUE_SEARCH)
        {
            WI_ASSERT(false);
            RESULT_NORETURN_RESULT(HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION));
        }
#endif
    }

    __declspec(noinline) inline HRESULT ResultFromException(const DiagnosticsInfo& diagnostics, SupportedExceptions supported, IFunctor& functor) WI_NOEXCEPT
    {
#ifdef RESULT_DEBUG
        // We can't do debug SEH handling if the caller also wants a shot at mapping the exceptions
        // themselves or if the caller doesn't want to fail-fast unknown exceptions
        if ((g_pfnResultFromCaughtException == nullptr) && g_fResultFailFastUnknownExceptions)
        {
            return wil::details::ResultFromExceptionSeh(diagnostics, _ReturnAddress(), supported, functor);
        }
#endif
        try
        {
            return functor.Run();
        }
        catch (...)
        {
            return wil::details::ReportFailure_CaughtException<FailureType::Log>(__R_DIAGNOSTICS(diagnostics), _ReturnAddress(), supported);
        }
    }

    __declspec(noinline) inline HRESULT ResultFromExceptionDebug(
        const DiagnosticsInfo& diagnostics, SupportedExceptions supported, IFunctor& functor) WI_NOEXCEPT
    {
        return wil::details::ResultFromExceptionSeh(diagnostics, _ReturnAddress(), supported, functor);
    }

    // Exception guard -- catch exceptions and log them (or handle them with a custom callback)
    // WARNING: may throw an exception...
    inline HRESULT __stdcall RunFunctorWithExceptionFilter(IFunctor& functor, IFunctorHost& host, void* returnAddress)
    {
        try
        {
            return host.Run(functor);
        }
        catch (...)
        {
            // Note that the host may choose to re-throw, throw a normalized exception, return S_OK and eat the exception or
            // return the remapped failure.
            return host.ExceptionThrown(returnAddress);
        }
    }

    WI_HEADER_INITIALIZATION_FUNCTION(InitializeResultExceptions, [] {
        g_pfnRunFunctorWithExceptionFilter = RunFunctorWithExceptionFilter;
        g_pfnRethrow = Rethrow;
        g_pfnThrowResultException = ThrowResultExceptionInternal;
        g_pfnResultFromCaughtExceptionInternal = ResultFromCaughtExceptionInternal;
        return 1;
    });
}
/// @endcond

//! A lambda-based exception guard that can vary the supported exception types.
//! This function accepts a lambda and diagnostics information as its parameters and executes that lambda
//! under a try/catch(...) block.  All exceptions are caught and the function reports the exception information
//! and diagnostics to telemetry on failure.  An HRESULT is returned that maps to the exception.
//!
//! Note that an overload exists that does not report failures to telemetry at all.  This version should be preferred
//! to that version.  Also note that neither of these versions are preferred over using try catch blocks to accomplish
//! the same thing as they will be more efficient.
//! ~~~~
//! return wil::ResultFromException(WI_DIAGNOSTICS_INFO, [&]
//! {
//!     // exception-based code
//!     // telemetry is reported with full exception information
//! });
//! ~~~~
//! @param diagnostics  Always pass WI_DIAGNOSTICS_INFO as the first parameter
//! @param supported    What kind of exceptions you want to support
//! @param functor      A lambda that accepts no parameters; any return value is ignored
//! @return             S_OK on success (no exception thrown) or an error based upon the exception thrown
template <typename Functor>
__forceinline HRESULT ResultFromException(const DiagnosticsInfo& diagnostics, SupportedExceptions supported, Functor&& functor) WI_NOEXCEPT
{
    static_assert(details::functor_tag<ErrorReturn::None, Functor>::value != details::tag_return_other::value, "Functor must return void or HRESULT");
    typename details::functor_tag<ErrorReturn::None, Functor>::template functor_wrapper<Functor> functorObject(
        wistd::forward<Functor>(functor));

    return wil::details::ResultFromException(diagnostics, supported, functorObject);
}

//! A lambda-based exception guard.
//! This overload uses SupportedExceptions::Known by default.  See @ref ResultFromException for more detailed information.
template <typename Functor>
__forceinline HRESULT ResultFromException(const DiagnosticsInfo& diagnostics, Functor&& functor) WI_NOEXCEPT
{
    return ResultFromException(diagnostics, SupportedExceptions::Known, wistd::forward<Functor>(functor));
}

//! A lambda-based exception guard that does not report failures to telemetry.
//! This function accepts a lambda as it's only parameter and executes that lambda under a try/catch(...) block.
//! All exceptions are caught and the function returns an HRESULT mapping to the exception.
//!
//! This version (taking only a lambda) does not report failures to telemetry.  An overload with the same name
//! can be utilized by passing `WI_DIAGNOSTICS_INFO` as the first parameter and the lambda as the second parameter
//! to report failure information to telemetry.
//! ~~~~
//! hr = wil::ResultFromException([&]
//! {
//!     // exception-based code
//!     // the conversion of exception to HRESULT doesn't report telemetry
//! });
//!
//! hr = wil::ResultFromException(WI_DIAGNOSTICS_INFO, [&]
//! {
//!     // exception-based code
//!     // telemetry is reported with full exception information
//! });
//! ~~~~
//! @param functor  A lambda that accepts no parameters; any return value is ignored
//! @return         S_OK on success (no exception thrown) or an error based upon the exception thrown
template <typename Functor>
inline HRESULT ResultFromException(Functor&& functor) WI_NOEXCEPT
try
{
    static_assert(details::functor_tag<ErrorReturn::None, Functor>::value == details::tag_return_void::value, "Functor must return void");
    typename details::functor_tag<ErrorReturn::None, Functor>::template functor_wrapper<Functor> functorObject(
        wistd::forward<Functor>(functor));

    functorObject.Run();
    return S_OK;
}
catch (...)
{
    return ResultFromCaughtException();
}

//! A lambda-based exception guard that can identify the origin of unknown exceptions and can vary the supported exception types.
//! Functionally this is nearly identical to the corresponding @ref ResultFromException function with the exception
//! that it utilizes structured exception handling internally to be able to terminate at the point where a unknown
//! exception is thrown, rather than after that unknown exception has been unwound.  Though less efficient, this leads
//! to a better debugging experience when analyzing unknown exceptions.
//!
//! For example:
//! ~~~~
//! hr = wil::ResultFromExceptionDebug(WI_DIAGNOSTICS_INFO, [&]
//! {
//!     FunctionWhichMayThrow();
//! });
//! ~~~~
//! Assume FunctionWhichMayThrow() has a bug in it where it accidentally does a `throw E_INVALIDARG;`.  This ends up
//! throwing a `long` as an exception object which is not what the caller intended.  The normal @ref ResultFromException
//! would fail-fast when this is encountered, but it would do so AFTER FunctionWhichMayThrow() is already off of the
//! stack and has been unwound.  Because SEH is used for ResultFromExceptionDebug, the fail-fast occurs with everything
//! leading up to and including the `throw INVALIDARG;` still on the stack (and easily debuggable).
//!
//! The penalty paid for using this, however, is efficiency.  It's far less efficient as a general pattern than either
//! using ResultFromException directly or especially using try with CATCH_ macros directly.  Still it's helpful to deploy
//! selectively to isolate issues a component may be having with unknown/unhandled exceptions.
//!
//! The ability to vary the SupportedExceptions that this routine provides adds the ability to track down unexpected
//! exceptions not falling into the supported category easily through fail-fast.  For example, by not supporting any
//! exception, you can use this function to quickly add an exception guard that will fail-fast any exception at the point
//! the exception occurs (the throw) in a codepath where the origination of unknown exceptions need to be tracked down.
//!
//! This will fail-fast and stop on std::exception based exceptions (but not Platform::Exception^ or wil::ResultException).
//! Using this can help isolate where an unexpected exception is being generated from.
//! @param diagnostics  Always pass WI_DIAGNOSTICS_INFO as the first parameter
//! @param supported    What kind of exceptions you want to support
//! @param functor      A lambda that accepts no parameters; any return value is ignored
//! @return             S_OK on success (no exception thrown) or an error based upon the exception thrown
template <typename Functor>
__forceinline HRESULT ResultFromExceptionDebug(const DiagnosticsInfo& diagnostics, SupportedExceptions supported, Functor&& functor) WI_NOEXCEPT
{
    static_assert(details::functor_tag<ErrorReturn::None, Functor>::value == details::tag_return_void::value, "Functor must return void");
    typename details::functor_tag<ErrorReturn::None, Functor>::template functor_wrapper<Functor> functorObject(
        wistd::forward<Functor>(functor));

    return wil::details::ResultFromExceptionDebug(diagnostics, supported, functorObject);
}

//! A lambda-based exception guard that can identify the origin of unknown exceptions.
//! This overload uses SupportedExceptions::Known by default.  See @ref ResultFromExceptionDebug for more detailed information.
template <typename Functor>
__forceinline HRESULT ResultFromExceptionDebug(const DiagnosticsInfo& diagnostics, Functor&& functor) WI_NOEXCEPT
{
    static_assert(details::functor_tag<ErrorReturn::None, Functor>::value == details::tag_return_void::value, "Functor must return void");
    typename details::functor_tag<ErrorReturn::None, Functor>::template functor_wrapper<Functor> functorObject(
        wistd::forward<Functor>(functor));

    return wil::details::ResultFromExceptionDebug(diagnostics, SupportedExceptions::Known, functorObject);
}

//! A fail-fast based exception guard.
//! Technically this is an overload of @ref ResultFromExceptionDebug that uses SupportedExceptions::None by default.  Any uncaught
//! exception that makes it back to this guard would result in a fail-fast at the point the exception is thrown.
template <typename Functor>
__forceinline void FailFastException(const DiagnosticsInfo& diagnostics, Functor&& functor) WI_NOEXCEPT
{
    static_assert(details::functor_tag<ErrorReturn::None, Functor>::value == details::tag_return_void::value, "Functor must return void");
    typename details::functor_tag<ErrorReturn::None, Functor>::template functor_wrapper<Functor> functorObject(
        wistd::forward<Functor>(functor));

    wil::details::ResultFromExceptionDebug(diagnostics, SupportedExceptions::None, functorObject);
}

/// @cond
namespace details
{

#endif // WIL_ENABLE_EXCEPTIONS

    // Exception guard -- catch exceptions and log them (or handle them with a custom callback)
    // WARNING: may throw an exception...
    inline __declspec(noinline) HRESULT RunFunctor(IFunctor& functor, IFunctorHost& host)
    {
        if (g_pfnRunFunctorWithExceptionFilter)
        {
            return g_pfnRunFunctorWithExceptionFilter(functor, host, _ReturnAddress());
        }

        return host.Run(functor);
    }

    // Returns true if a debugger should be considered to be connected.
    // Modules can force this on through setting g_fIsDebuggerPresent explicitly (useful for live debugging),
    // they can provide a callback function by setting g_pfnIsDebuggerPresent (useful for kernel debbugging),
    // and finally the user-mode check (IsDebuggerPrsent) is checked. IsDebuggerPresent is a fast call
    inline bool IsDebuggerPresent()
    {
        return g_fIsDebuggerPresent ||
               ((g_pfnIsDebuggerPresent != nullptr) ? g_pfnIsDebuggerPresent() : (::IsDebuggerPresent() != FALSE));
    }

    //*****************************************************************************
    // Shared Reporting -- all reporting macros bubble up through this codepath
    //*****************************************************************************

    inline void LogFailure(
        __R_FN_PARAMS_FULL,
        FailureType type,
        const ResultStatus& resultPair,
        _In_opt_ PCWSTR message,
        bool fWantDebugString,
        _Out_writes_(debugStringSizeChars) _Post_z_ PWSTR debugString,
        _Pre_satisfies_(debugStringSizeChars > 0) size_t debugStringSizeChars,
        _Out_writes_(callContextStringSizeChars) _Post_z_ PSTR callContextString,
        _Pre_satisfies_(callContextStringSizeChars > 0) size_t callContextStringSizeChars,
        FailureFlags flags,
        _Out_ FailureInfo* failure) WI_NOEXCEPT
    {
        debugString[0] = L'\0';
        callContextString[0] = L'\0';

        static long volatile s_failureId = 0;

        failure->hr = resultPair.hr;
        failure->status = resultPair.status;

        int failureCount = 0;
        switch (type)
        {
        case FailureType::Exception:
            failureCount = RecordException(failure->hr);
            break;
        case FailureType::Return:
            failureCount = RecordReturn(failure->hr);
            break;
        case FailureType::Log:
            if (SUCCEEDED(failure->hr))
            {
                // If you hit this assert (or are reviewing this failure telemetry), then most likely you are trying to log
                // success using one of the WIL macros.  Example:
                //      LOG_HR(S_OK);
                // Instead, use one of the forms that conditionally logs based upon the error condition:
                //      LOG_IF_FAILED(hr);

                WI_USAGE_ERROR_FORWARD("CALLER BUG: Macro usage error detected.  Do not LOG_XXX success.");
                failure->hr = __HRESULT_FROM_WIN32(ERROR_ASSERTION_FAILURE);
                failure->status = wil::details::HrToNtStatus(failure->hr);
            }
            failureCount = RecordLog(failure->hr);
            break;
        case FailureType::FailFast:
            failureCount = RecordFailFast(failure->hr);
            break;
        };

        failure->type = type;
        failure->flags = flags;
        WI_SetFlagIf(failure->flags, FailureFlags::NtStatus, resultPair.kind == ResultStatus::Kind::NtStatus);
        failure->failureId = ::InterlockedIncrementNoFence(&s_failureId);
        failure->pszMessage = ((message != nullptr) && (message[0] != L'\0')) ? message : nullptr;
        failure->threadId = ::GetCurrentThreadId();
        failure->pszFile = fileName;
        failure->uLineNumber = lineNumber;
        failure->cFailureCount = failureCount;
        failure->pszCode = code;
        failure->pszFunction = functionName;
        failure->returnAddress = returnAddress;
        failure->callerReturnAddress = callerReturnAddress;
        failure->pszCallContext = nullptr;
        ::ZeroMemory(&failure->callContextCurrent, sizeof(failure->callContextCurrent));
        ::ZeroMemory(&failure->callContextOriginating, sizeof(failure->callContextOriginating));
        failure->pszModule = (g_pfnGetModuleName != nullptr) ? g_pfnGetModuleName() : nullptr;

        // Process failure notification / adjustments
        if (details::g_pfnNotifyFailure)
        {
            details::g_pfnNotifyFailure(failure);
        }

        // Completes filling out failure, notifies thread-based callbacks and the telemetry callback
        if (details::g_pfnGetContextAndNotifyFailure)
        {
            details::g_pfnGetContextAndNotifyFailure(failure, callContextString, callContextStringSizeChars);
        }

        // Allow hooks to inspect the failure before acting upon it
        if (details::g_pfnLoggingCallback)
        {
            details::g_pfnLoggingCallback(*failure);
        }

        // If the hook is enabled then it will be given the opportunity to call RoOriginateError to greatly improve the diagnostic experience
        // for uncaught exceptions.  In cases where we will be throwing a C++/CX Platform::Exception we should avoid originating because the
        // CX runtime will be doing that for us.  fWantDebugString is only set to true when the caller will be throwing a Platform::Exception.
        if (details::g_pfnOriginateCallback && !fWantDebugString && WI_IsFlagClear(failure->flags, FailureFlags::RequestSuppressTelemetry))
        {
            details::g_pfnOriginateCallback(*failure);
        }

        if (SUCCEEDED(failure->hr))
        {
            // Caller bug: Leaking a success code into a failure-only function
            FAIL_FAST_IMMEDIATE_IF(type != FailureType::FailFast);
            failure->hr = E_UNEXPECTED;
            failure->status = wil::details::HrToNtStatus(failure->hr);
        }

        bool const fUseOutputDebugString = IsDebuggerPresent() && g_fResultOutputDebugString &&
                                           WI_IsFlagClear(failure->flags, FailureFlags::RequestSuppressTelemetry);

        // We need to generate the logging message if:
        // * We're logging to OutputDebugString
        // * OR the caller asked us to (generally for attaching to a C++/CX exception)
        if (fWantDebugString || fUseOutputDebugString)
        {
            // Call the logging callback (if present) to allow them to generate the debug string that will be pushed to the
            // console or the platform exception object if the caller desires it.
            if ((g_pfnResultLoggingCallback != nullptr) && !g_resultMessageCallbackSet)
            {
                g_pfnResultLoggingCallback(failure, debugString, debugStringSizeChars);
            }

            // The callback only optionally needs to supply the debug string -- if the callback didn't populate it, yet we still
            // want it for OutputDebugString or exception message, then generate the default string.
            if (debugString[0] == L'\0')
            {
                GetFailureLogString(debugString, debugStringSizeChars, *failure);
            }

            if (fUseOutputDebugString)
            {
                ::OutputDebugStringW(debugString);
            }
        }
        else
        {
            // [deprecated behavior]
            // This callback was at one point *always* called for all failures, so we continue to call it for failures even when
            // we don't need to generate the debug string information (when the callback was supplied directly).  We can avoid
            // this if the caller used the explicit function (through g_resultMessageCallbackSet)
            if ((g_pfnResultLoggingCallback != nullptr) && !g_resultMessageCallbackSet)
            {
                g_pfnResultLoggingCallback(failure, nullptr, 0);
            }
        }

        if ((WI_IsFlagSet(failure->flags, FailureFlags::RequestDebugBreak) || g_fBreakOnFailure) && (g_pfnDebugBreak != nullptr))
        {
            g_pfnDebugBreak();
        }
    }

    inline RESULT_NORETURN void __stdcall WilFailFast(const wil::FailureInfo& failure)
    {
        if (g_pfnWilFailFast)
        {
            g_pfnWilFailFast(failure);
        }

#ifdef RESULT_RAISE_FAST_FAIL_EXCEPTION
        // Use of this macro is an ODR violation - use the callback instead.  This will be removed soon.
        RESULT_RAISE_FAST_FAIL_EXCEPTION;
#endif

        // Before we fail fast in this method, give the [optional] RoFailFastWithErrorContext a try.
        if (g_pfnFailfastWithContextCallback)
        {
            g_pfnFailfastWithContextCallback(failure);
        }

        // parameter 0 is the !analyze code (FAST_FAIL_FATAL_APP_EXIT)
        EXCEPTION_RECORD exr{};
        exr.NumberParameters = 1; // default to be safe, see below
        // NOLINTNEXTLINE(readability-redundant-casting): STATUS_ macros inconsistently defined in Windows headers
        exr.ExceptionCode = static_cast<DWORD>(STATUS_STACK_BUFFER_OVERRUN); // 0xC0000409
        exr.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
        exr.ExceptionInformation[0] = FAST_FAIL_FATAL_APP_EXIT; // see winnt.h, generated from minkernel\published\base\ntrtl_x.w
        if (failure.returnAddress == nullptr) // FailureInfo does not have _ReturnAddress, have RaiseFailFastException generate it
        {
            // passing ExceptionCode 0xC0000409 and one param with FAST_FAIL_APP_EXIT will use existing
            // !analyze functionality to crawl the stack looking for the HRESULT
            // don't pass a 0 HRESULT in param 1 because that will result in worse bucketing.
            WilRaiseFailFastException(&exr, nullptr, FAIL_FAST_GENERATE_EXCEPTION_ADDRESS);
        }
        else // use FailureInfo caller address
        {
            // parameter 1 is the failing HRESULT
            // parameter 2 is the line number.  This is never used for bucketing (due to code churn causing re-bucketing) but is available in the dump's
            // exception record to aid in failure locality. Putting it here prevents it from being poisoned in triage dumps.
            exr.NumberParameters = 3;
            exr.ExceptionInformation[1] = failure.hr;
            exr.ExceptionInformation[2] = failure.uLineNumber;
            exr.ExceptionAddress = failure.returnAddress;
            WilRaiseFailFastException(&exr, nullptr, 0 /* do not generate exception address */);
        }
    }

    template <FailureType T>
    inline __declspec(noinline) void ReportFailure_Return(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, PCWSTR message, ReportFailureOptions options, FailureFlags flags)
    {
        bool needPlatformException =
            ((T == FailureType::Exception) && WI_IsFlagClear(options, ReportFailureOptions::MayRethrow) &&
             (g_pfnThrowPlatformException != nullptr) &&
             (g_fResultThrowPlatformException || WI_IsFlagSet(options, ReportFailureOptions::ForcePlatformException)));

        FailureInfo failure;
        wchar_t debugString[2048];
        char callContextString[1024];

        LogFailure(
            __R_FN_CALL_FULL,
            T,
            resultPair,
            message,
            needPlatformException,
            debugString,
            ARRAYSIZE(debugString),
            callContextString,
            ARRAYSIZE(callContextString),
            flags,
            &failure);

        if (WI_IsFlagSet(failure.flags, FailureFlags::RequestFailFast))
        {
            WilFailFast(failure);
        }
    }

    template <FailureType T, bool SuppressAction>
    inline __declspec(noinline) void ReportFailure_Base(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, PCWSTR message, ReportFailureOptions options, FailureFlags flags)
    {
        ReportFailure_Return<T>(__R_FN_CALL_FULL, resultPair, message, options, flags);
    }

    template <FailureType T>
    inline __declspec(noinline) RESULT_NORETURN void ReportFailure_NoReturn(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, PCWSTR message, ReportFailureOptions options)
    {
        bool needPlatformException =
            ((T == FailureType::Exception) && WI_IsFlagClear(options, ReportFailureOptions::MayRethrow) &&
             (g_pfnThrowPlatformException != nullptr) &&
             (g_fResultThrowPlatformException || WI_IsFlagSet(options, ReportFailureOptions::ForcePlatformException)));

        FailureInfo failure;
        wchar_t debugString[2048];
        char callContextString[1024];

        LogFailure(
            __R_FN_CALL_FULL,
            T,
            resultPair,
            message,
            needPlatformException,
            debugString,
            ARRAYSIZE(debugString),
            callContextString,
            ARRAYSIZE(callContextString),
            FailureFlags::None,
            &failure);
        __WI_SUPPRESS_BREAKING_WARNINGS_S
        if ((T == FailureType::FailFast) || WI_IsFlagSet(failure.flags, FailureFlags::RequestFailFast))
        {
            WilFailFast(failure);
        }
        else
        {
            if (needPlatformException)
            {
                g_pfnThrowPlatformException(failure, debugString);
            }

            if (WI_IsFlagSet(options, ReportFailureOptions::MayRethrow))
            {
                RethrowCaughtException();
            }

            ThrowResultException(failure);

            // Wil was instructed to throw, but doesn't have any capability to do so (global function pointers are not setup)
            WilFailFast(failure);
        }
        __WI_SUPPRESS_BREAKING_WARNINGS_E
    }

    template <>
    inline __declspec(noinline) RESULT_NORETURN void ReportFailure_Base<FailureType::FailFast, false>(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, PCWSTR message, ReportFailureOptions options, FailureFlags)
    {
        ReportFailure_NoReturn<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair, message, options);
    }

    template <>
    inline __declspec(noinline) RESULT_NORETURN void ReportFailure_Base<FailureType::Exception, false>(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, PCWSTR message, ReportFailureOptions options, FailureFlags)
    {
        ReportFailure_NoReturn<FailureType::Exception>(__R_FN_CALL_FULL, resultPair, message, options);
    }

    __declspec(noinline) inline void ReportFailure(
        __R_FN_PARAMS_FULL, FailureType type, const ResultStatus& resultPair, _In_opt_ PCWSTR message, ReportFailureOptions options)
    {
        switch (type)
        {
        case FailureType::Exception:
            ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, resultPair, message, options);
            break;
        case FailureType::FailFast:
            ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair, message, options);
            break;
        case FailureType::Log:
            ReportFailure_Base<FailureType::Log>(__R_FN_CALL_FULL, resultPair, message, options);
            break;
        case FailureType::Return:
            ReportFailure_Base<FailureType::Return>(__R_FN_CALL_FULL, resultPair, message, options);
            break;
        }
    }

    template <FailureType T>
    inline ResultStatus ReportFailure_CaughtExceptionCommon(
        __R_FN_PARAMS_FULL,
        _Inout_updates_(debugStringChars) PWSTR debugString,
        _Pre_satisfies_(debugStringChars > 0) size_t debugStringChars,
        SupportedExceptions supported)
    {
        bool isNormalized = false;
        auto length = wcslen(debugString);
        WI_ASSERT(length < debugStringChars);
        ResultStatus resultPair;
        if (details::g_pfnResultFromCaughtExceptionInternal)
        {
            resultPair = details::g_pfnResultFromCaughtExceptionInternal(debugString + length, debugStringChars - length, &isNormalized);
        }

        const bool known = (FAILED(resultPair.hr));
        if (!known)
        {
            resultPair = ResultStatus::FromResult(__HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION));
        }

        ReportFailureOptions options = ReportFailureOptions::ForcePlatformException;
        WI_SetFlagIf(options, ReportFailureOptions::MayRethrow, isNormalized);

        if ((supported == SupportedExceptions::None) || ((supported == SupportedExceptions::Known) && !known) ||
            ((supported == SupportedExceptions::Thrown) && !isNormalized) ||
            ((supported == SupportedExceptions::Default) && !known && g_fResultFailFastUnknownExceptions))
        {
            // By default WIL will issue a fail fast for unrecognized exception types.  Wil recognizes any std::exception or
            // wil::ResultException based types and Platform::Exception^, so there aren't too many valid exception types which
            // could cause this.  Those that are valid, should be handled by remapping the exception callback.  Those that are not
            // valid should be found and fixed (meaningless accidents like 'throw hr;'). The caller may also be requesting
            // non-default behavior to fail-fast more frequently (primarily for debugging unknown exceptions).
            ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair, debugString, options);
        }
        else
        {
            ReportFailure_Base<T>(__R_FN_CALL_FULL, resultPair, debugString, options);
        }

        return resultPair;
    }

    template <FailureType T>
    inline ResultStatus RESULT_NORETURN ReportFailure_CaughtExceptionCommonNoReturnBase(
        __R_FN_PARAMS_FULL,
        _Inout_updates_(debugStringChars) PWSTR debugString,
        _Pre_satisfies_(debugStringChars > 0) size_t debugStringChars,
        SupportedExceptions supported)
    {
        bool isNormalized = false;
        const auto length = wcslen(debugString);
        WI_ASSERT(length < debugStringChars);
        ResultStatus resultPair;
        if (details::g_pfnResultFromCaughtExceptionInternal)
        {
            resultPair = details::g_pfnResultFromCaughtExceptionInternal(debugString + length, debugStringChars - length, &isNormalized);
        }

        const bool known = (FAILED(resultPair.hr));
        if (!known)
        {
            resultPair = ResultStatus::FromResult(__HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION));
        }

        ReportFailureOptions options = ReportFailureOptions::ForcePlatformException;
        WI_SetFlagIf(options, ReportFailureOptions::MayRethrow, isNormalized);

        if ((supported == SupportedExceptions::None) || ((supported == SupportedExceptions::Known) && !known) ||
            ((supported == SupportedExceptions::Thrown) && !isNormalized) ||
            ((supported == SupportedExceptions::Default) && !known && g_fResultFailFastUnknownExceptions))
        {
            // By default WIL will issue a fail fast for unrecognized exception types.  Wil recognizes any std::exception or
            // wil::ResultException based types and Platform::Exception^, so there aren't too many valid exception types which
            // could cause this.  Those that are valid, should be handled by remapping the exception callback.  Those that are not
            // valid should be found and fixed (meaningless accidents like 'throw hr;'). The caller may also be requesting
            // non-default behavior to fail-fast more frequently (primarily for debugging unknown exceptions).
            ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair, debugString, options);
        }
        else
        {
            ReportFailure_Base<T>(__R_FN_CALL_FULL, resultPair, debugString, options);
        }

        RESULT_NORETURN_RESULT(resultPair);
    }

    template <>
    inline RESULT_NORETURN ResultStatus ReportFailure_CaughtExceptionCommon<FailureType::FailFast>(
        __R_FN_PARAMS_FULL,
        _Inout_updates_(debugStringChars) PWSTR debugString,
        _Pre_satisfies_(debugStringChars > 0) size_t debugStringChars,
        SupportedExceptions supported)
    {
        RESULT_NORETURN_RESULT(ReportFailure_CaughtExceptionCommonNoReturnBase<FailureType::FailFast>(
            __R_FN_CALL_FULL, debugString, debugStringChars, supported));
    }

    template <>
    inline RESULT_NORETURN ResultStatus ReportFailure_CaughtExceptionCommon<FailureType::Exception>(
        __R_FN_PARAMS_FULL,
        _Inout_updates_(debugStringChars) PWSTR debugString,
        _Pre_satisfies_(debugStringChars > 0) size_t debugStringChars,
        SupportedExceptions supported)
    {
        RESULT_NORETURN_RESULT(ReportFailure_CaughtExceptionCommonNoReturnBase<FailureType::Exception>(
            __R_FN_CALL_FULL, debugString, debugStringChars, supported));
    }

    template <FailureType T>
    inline void ReportFailure_Msg(__R_FN_PARAMS_FULL, const ResultStatus& resultPair, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);
        ReportFailure_Base<T>(__R_FN_CALL_FULL, resultPair, message);
    }

    template <>
    inline RESULT_NORETURN void ReportFailure_Msg<FailureType::FailFast>(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);
        ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair, message);
    }

    template <>
    inline RESULT_NORETURN void ReportFailure_Msg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, const ResultStatus& resultPair, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);
        ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, resultPair, message);
    }

    template <FailureType T>
    inline void ReportFailure_ReplaceMsg(__R_FN_PARAMS_FULL, HRESULT hr, PCSTR formatString, ...)
    {
        va_list argList;
        va_start(argList, formatString);
        ReportFailure_Msg<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
    }

    template <FailureType T>
    __declspec(noinline) inline void ReportFailure_Hr(__R_FN_PARAMS_FULL, HRESULT hr, FailureFlags flags)
    {
        ReportFailure_Base<T>(
            __R_FN_CALL_FULL, ResultStatus::FromResult(hr), nullptr /*message*/, ReportFailureOptions::None /*options*/, flags);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN void ReportFailure_Hr<FailureType::FailFast>(__R_FN_PARAMS_FULL, HRESULT hr, FailureFlags)
    {
        ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN void ReportFailure_Hr<FailureType::Exception>(__R_FN_PARAMS_FULL, HRESULT hr, FailureFlags)
    {
        ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
    }

    __declspec(noinline) inline void ReportFailure_Hr(__R_FN_PARAMS_FULL, FailureType type, HRESULT hr)
    {
        switch (type)
        {
        case FailureType::Exception:
            ReportFailure_Hr<FailureType::Exception>(__R_FN_CALL_FULL, hr);
            break;
        case FailureType::FailFast:
            ReportFailure_Hr<FailureType::FailFast>(__R_FN_CALL_FULL, hr);
            break;
        case FailureType::Log:
            ReportFailure_Hr<FailureType::Log>(__R_FN_CALL_FULL, hr);
            break;
        case FailureType::Return:
            ReportFailure_Hr<FailureType::Return>(__R_FN_CALL_FULL, hr);
            break;
        }
    }

    template <FailureType T>
    _Success_(true)
    _Translates_Win32_to_HRESULT_(err)
    __declspec(noinline) inline HRESULT ReportFailure_Win32(__R_FN_PARAMS_FULL, DWORD err)
    {
        const auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Base<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        return hr;
    }

    template <>
    _Success_(true)
    _Translates_Win32_to_HRESULT_(err)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_Win32<FailureType::FailFast>(__R_FN_PARAMS_FULL, DWORD err)
    {
        const auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        RESULT_NORETURN_RESULT(hr);
    }

    template <>
    _Success_(true)
    _Translates_Win32_to_HRESULT_(err)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_Win32<FailureType::Exception>(__R_FN_PARAMS_FULL, DWORD err)
    {
        const auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        RESULT_NORETURN_RESULT(hr);
    }

    template <FailureType T>
    __declspec(noinline) inline DWORD ReportFailure_GetLastError(__R_FN_PARAMS_FULL)
    {
        const auto err = GetLastErrorFail(__R_FN_CALL_FULL);
        const auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Base<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        ::SetLastError(err);
        return err;
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN DWORD ReportFailure_GetLastError<FailureType::FailFast>(__R_FN_PARAMS_FULL)
    {
        const auto err = GetLastErrorFail(__R_FN_CALL_FULL);
        const auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        RESULT_NORETURN_RESULT(err);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN DWORD ReportFailure_GetLastError<FailureType::Exception>(__R_FN_PARAMS_FULL)
    {
        const auto err = GetLastErrorFail(__R_FN_CALL_FULL);
        const auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        RESULT_NORETURN_RESULT(err);
    }

    template <FailureType T>
    _Success_(true)
    _Translates_last_error_to_HRESULT_
    __declspec(noinline) inline HRESULT ReportFailure_GetLastErrorHr(__R_FN_PARAMS_FULL)
    {
        const auto hr = GetLastErrorFailHr(__R_FN_CALL_FULL);
        ReportFailure_Base<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        return hr;
    }

    template <>
    _Success_(true)
    _Translates_last_error_to_HRESULT_
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_GetLastErrorHr<FailureType::FailFast>(__R_FN_PARAMS_FULL)
    {
        const auto hr = GetLastErrorFailHr(__R_FN_CALL_FULL);
        ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        RESULT_NORETURN_RESULT(hr);
    }

    template <>
    _Success_(true)
    _Translates_last_error_to_HRESULT_
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_GetLastErrorHr<FailureType::Exception>(__R_FN_PARAMS_FULL)
    {
        const auto hr = GetLastErrorFailHr(__R_FN_CALL_FULL);
        ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr));
        RESULT_NORETURN_RESULT(hr);
    }

    template <FailureType T>
    _Success_(true)
    _Translates_NTSTATUS_to_HRESULT_(status)
    __declspec(noinline) inline HRESULT ReportFailure_NtStatus(__R_FN_PARAMS_FULL, NTSTATUS status)
    {
        const auto resultPair = ResultStatus::FromStatus(status);
        ReportFailure_Base<T>(__R_FN_CALL_FULL, resultPair);
        return resultPair.hr;
    }

    template <>
    _Success_(true)
    _Translates_NTSTATUS_to_HRESULT_(status)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_NtStatus<FailureType::FailFast>(__R_FN_PARAMS_FULL, NTSTATUS status)
    {
        const auto resultPair = ResultStatus::FromStatus(status);
        ReportFailure_Base<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair);
        RESULT_NORETURN_RESULT(resultPair.hr);
    }

    template <>
    _Success_(true)
    _Translates_NTSTATUS_to_HRESULT_(status)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_NtStatus<FailureType::Exception>(__R_FN_PARAMS_FULL, NTSTATUS status)
    {
        const auto resultPair = ResultStatus::FromStatus(status);
        ReportFailure_Base<FailureType::Exception>(__R_FN_CALL_FULL, resultPair);
        RESULT_NORETURN_RESULT(resultPair.hr);
    }

    template <FailureType T>
    __declspec(noinline) inline HRESULT ReportFailure_CaughtException(__R_FN_PARAMS_FULL, SupportedExceptions supported)
    {
        wchar_t message[2048]{};
        return ReportFailure_CaughtExceptionCommon<T>(__R_FN_CALL_FULL, message, ARRAYSIZE(message), supported).hr;
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN HRESULT
    ReportFailure_CaughtException<FailureType::FailFast>(__R_FN_PARAMS_FULL, SupportedExceptions supported)
    {
        wchar_t message[2048]{};
        RESULT_NORETURN_RESULT(
            ReportFailure_CaughtExceptionCommon<FailureType::FailFast>(__R_FN_CALL_FULL, message, ARRAYSIZE(message), supported).hr);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN HRESULT
    ReportFailure_CaughtException<FailureType::Exception>(__R_FN_PARAMS_FULL, SupportedExceptions supported)
    {
        wchar_t message[2048]{};
        RESULT_NORETURN_RESULT(
            ReportFailure_CaughtExceptionCommon<FailureType::Exception>(__R_FN_CALL_FULL, message, ARRAYSIZE(message), supported).hr);
    }

    template <FailureType T>
    __declspec(noinline) inline void ReportFailure_HrMsg(__R_FN_PARAMS_FULL, HRESULT hr, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        ReportFailure_Msg<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN void ReportFailure_HrMsg<FailureType::FailFast>(
        __R_FN_PARAMS_FULL, HRESULT hr, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        ReportFailure_Msg<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN void ReportFailure_HrMsg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, HRESULT hr, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        ReportFailure_Msg<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
    }

    template <FailureType T>
    _Success_(true)
    _Translates_Win32_to_HRESULT_(err)
    __declspec(noinline) inline HRESULT ReportFailure_Win32Msg(__R_FN_PARAMS_FULL, DWORD err, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Msg<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        return hr;
    }

    template <>
    _Success_(true)
    _Translates_Win32_to_HRESULT_(err)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_Win32Msg<FailureType::FailFast>(
        __R_FN_PARAMS_FULL, DWORD err, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Msg<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        RESULT_NORETURN_RESULT(hr);
    }

    template <>
    _Success_(true)
    _Translates_Win32_to_HRESULT_(err)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_Win32Msg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, DWORD err, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Msg<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        RESULT_NORETURN_RESULT(hr);
    }

    template <FailureType T>
    __declspec(noinline) inline DWORD ReportFailure_GetLastErrorMsg(__R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto err = GetLastErrorFail(__R_FN_CALL_FULL);
        auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Msg<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        ::SetLastError(err);
        return err;
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN DWORD
    ReportFailure_GetLastErrorMsg<FailureType::FailFast>(__R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto err = GetLastErrorFail(__R_FN_CALL_FULL);
        auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Msg<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        RESULT_NORETURN_RESULT(err);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN DWORD ReportFailure_GetLastErrorMsg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto err = GetLastErrorFail(__R_FN_CALL_FULL);
        auto hr = __HRESULT_FROM_WIN32(err);
        ReportFailure_Msg<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        RESULT_NORETURN_RESULT(err);
    }

    template <FailureType T>
    _Success_(true)
    _Translates_last_error_to_HRESULT_
    __declspec(noinline) inline HRESULT ReportFailure_GetLastErrorHrMsg(__R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto hr = GetLastErrorFailHr(__R_FN_CALL_FULL);
        ReportFailure_Msg<T>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        return hr;
    }

    template <>
    _Success_(true)
    _Translates_last_error_to_HRESULT_
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_GetLastErrorHrMsg<FailureType::FailFast>(
        __R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto hr = GetLastErrorFailHr(__R_FN_CALL_FULL);
        ReportFailure_Msg<FailureType::FailFast>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        RESULT_NORETURN_RESULT(hr);
    }

    template <>
    _Success_(true)
    _Translates_last_error_to_HRESULT_
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_GetLastErrorHrMsg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        auto hr = GetLastErrorFailHr(__R_FN_CALL_FULL);
        ReportFailure_Msg<FailureType::Exception>(__R_FN_CALL_FULL, ResultStatus::FromResult(hr), formatString, argList);
        RESULT_NORETURN_RESULT(hr);
    }

    template <FailureType T>
    _Success_(true)
    _Translates_NTSTATUS_to_HRESULT_(status)
    __declspec(noinline) inline HRESULT ReportFailure_NtStatusMsg(
        __R_FN_PARAMS_FULL, NTSTATUS status, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        const auto resultPair = ResultStatus::FromStatus(status);
        ReportFailure_Msg<T>(__R_FN_CALL_FULL, resultPair, formatString, argList);
        return resultPair.hr;
    }

    template <>
    _Success_(true)
    _Translates_NTSTATUS_to_HRESULT_(status)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_NtStatusMsg<FailureType::FailFast>(
        __R_FN_PARAMS_FULL, NTSTATUS status, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        const auto resultPair = ResultStatus::FromStatus(status);
        ReportFailure_Msg<FailureType::FailFast>(__R_FN_CALL_FULL, resultPair, formatString, argList);
        RESULT_NORETURN_RESULT(resultPair.hr);
    }

    template <>
    _Success_(true)
    _Translates_NTSTATUS_to_HRESULT_(status)
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_NtStatusMsg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, NTSTATUS status, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        const auto resultPair = ResultStatus::FromStatus(status);
        ReportFailure_Msg<FailureType::Exception>(__R_FN_CALL_FULL, resultPair, formatString, argList);
        RESULT_NORETURN_RESULT(resultPair.hr);
    }

    template <FailureType T>
    __declspec(noinline) inline HRESULT ReportFailure_CaughtExceptionMsg(__R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        // Pre-populate the buffer with our message, the exception message will be added to it...
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);
        StringCchCatW(message, ARRAYSIZE(message), L" -- ");
        return ReportFailure_CaughtExceptionCommon<T>(__R_FN_CALL_FULL, message, ARRAYSIZE(message), SupportedExceptions::Default).hr;
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_CaughtExceptionMsg<FailureType::FailFast>(
        __R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        // Pre-populate the buffer with our message, the exception message will be added to it...
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);
        StringCchCatW(message, ARRAYSIZE(message), L" -- ");
        RESULT_NORETURN_RESULT(ReportFailure_CaughtExceptionCommon<FailureType::FailFast>(
                                   __R_FN_CALL_FULL, message, ARRAYSIZE(message), SupportedExceptions::Default)
                                   .hr);
    }

    template <>
    __declspec(noinline) inline RESULT_NORETURN HRESULT ReportFailure_CaughtExceptionMsg<FailureType::Exception>(
        __R_FN_PARAMS_FULL, _Printf_format_string_ PCSTR formatString, va_list argList)
    {
        // Pre-populate the buffer with our message, the exception message will be added to it...
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);
        StringCchCatW(message, ARRAYSIZE(message), L" -- ");
        RESULT_NORETURN_RESULT(ReportFailure_CaughtExceptionCommon<FailureType::Exception>(
                                   __R_FN_CALL_FULL, message, ARRAYSIZE(message), SupportedExceptions::Default)
                                   .hr);
    }

    //*****************************************************************************
    // Support for throwing custom exception types
    //*****************************************************************************

#ifdef WIL_ENABLE_EXCEPTIONS
    inline HRESULT GetErrorCode(_In_ ResultException& exception) WI_NOEXCEPT
    {
        return exception.GetErrorCode();
    }

    inline void SetFailureInfo(_In_ FailureInfo const& failure, _Inout_ ResultException& exception) WI_NOEXCEPT
    {
        exception.SetFailureInfo(failure);
    }

    // clang-format off
#ifdef __cplusplus_winrt
    inline HRESULT GetErrorCode(_In_ Platform::Exception^ exception) WI_NOEXCEPT
    {
        return exception->HResult;
    }

    inline void SetFailureInfo(_In_ FailureInfo const&, _Inout_ Platform::Exception^ exception) WI_NOEXCEPT
    {
        // no-op -- once a PlatformException^ is created, we can't modify the message, but this function must
        // exist to distinguish this from ResultException
    }
#endif
    // clang-format on

    template <typename T>
    RESULT_NORETURN inline void ReportFailure_CustomExceptionHelper(_Inout_ T& exception, __R_FN_PARAMS_FULL, _In_opt_ PCWSTR message = nullptr)
    {
        // When seeing the error: "cannot convert parameter 1 from 'XXX' to 'wil::ResultException &'"
        // Custom exceptions must be based upon either ResultException or Platform::Exception^ to be used with ResultException.h.
        // This compilation error indicates an attempt to throw an incompatible exception type.
        const HRESULT hr = GetErrorCode(exception);

        FailureInfo failure;
        wchar_t debugString[2048];
        char callContextString[1024];

        LogFailure(
            __R_FN_CALL_FULL,
            FailureType::Exception,
            ResultStatus::FromResult(hr),
            message,
            false, // false = does not need debug string
            debugString,
            ARRAYSIZE(debugString),
            callContextString,
            ARRAYSIZE(callContextString),
            FailureFlags::None,
            &failure);

        if (WI_IsFlagSet(failure.flags, FailureFlags::RequestFailFast))
        {
            WilFailFast(failure);
        }

        // push the failure info context into the custom exception class
        SetFailureInfo(failure, exception);

        throw exception;
    }

    template <typename T>
    __declspec(noinline) RESULT_NORETURN inline void ReportFailure_CustomException(__R_FN_PARAMS _In_ T exception)
    {
        __R_FN_LOCALS_RA;
        ReportFailure_CustomExceptionHelper(exception, __R_FN_CALL_FULL);
    }

    template <typename T>
    __declspec(noinline) RESULT_NORETURN inline void ReportFailure_CustomExceptionMsg(
        __R_FN_PARAMS _In_ T exception, _In_ _Printf_format_string_ PCSTR formatString, ...)
    {
        va_list argList;
        va_start(argList, formatString);
        wchar_t message[2048];
        PrintLoggingMessage(message, ARRAYSIZE(message), formatString, argList);

        __R_FN_LOCALS_RA;
        ReportFailure_CustomExceptionHelper(exception, __R_FN_CALL_FULL, message);
    }
#endif

    namespace __R_NS_NAME
    {
        //*****************************************************************************
        // Return Macros
        //*****************************************************************************

        __R_DIRECT_METHOD(void, Return_Hr)(__R_DIRECT_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Return>(__R_DIRECT_FN_CALL hr);
        }

        __R_DIRECT_METHOD(void, Return_HrSuppressTelemetry)(__R_DIRECT_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            const FailureFlags flags = FailureFlags::RequestSuppressTelemetry;
            wil::details::ReportFailure_Hr<FailureType::Return>(__R_DIRECT_FN_CALL hr, flags);
        }

        _Success_(true)
        _Translates_Win32_to_HRESULT_(err)
        __R_DIRECT_METHOD(HRESULT, Return_Win32)(__R_DIRECT_FN_PARAMS DWORD err) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            return wil::details::ReportFailure_Win32<FailureType::Return>(__R_DIRECT_FN_CALL err);
        }

        _Success_(true)
        _Translates_last_error_to_HRESULT_
        __R_DIRECT_METHOD(HRESULT, Return_GetLastError)(__R_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            return wil::details::ReportFailure_GetLastErrorHr<FailureType::Return>(__R_DIRECT_FN_CALL_ONLY);
        }

        _Success_(true)
        _Translates_NTSTATUS_to_HRESULT_(status)
        __R_DIRECT_METHOD(HRESULT, Return_NtStatus)(__R_DIRECT_FN_PARAMS NTSTATUS status) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            return wil::details::ReportFailure_NtStatus<FailureType::Return>(__R_DIRECT_FN_CALL status);
        }

#ifdef WIL_ENABLE_EXCEPTIONS
        __R_DIRECT_METHOD(HRESULT, Return_CaughtException)(__R_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            return wil::details::ReportFailure_CaughtException<FailureType::Return>(__R_DIRECT_FN_CALL_ONLY);
        }
#endif

        __R_DIRECT_METHOD(void, Return_HrMsg)
        (__R_DIRECT_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Return>(__R_DIRECT_FN_CALL hr, formatString, argList);
        }

        _Success_(true)
        _Translates_Win32_to_HRESULT_(err)
        __R_DIRECT_METHOD(HRESULT, Return_Win32Msg)
        (__R_DIRECT_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            return wil::details::ReportFailure_Win32Msg<FailureType::Return>(__R_DIRECT_FN_CALL err, formatString, argList);
        }

        _Success_(true)
        _Translates_last_error_to_HRESULT_
        __R_DIRECT_METHOD(HRESULT, Return_GetLastErrorMsg)
        (__R_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            return wil::details::ReportFailure_GetLastErrorHrMsg<FailureType::Return>(__R_DIRECT_FN_CALL formatString, argList);
        }

        _Success_(true)
        _Translates_NTSTATUS_to_HRESULT_(status)
        __R_DIRECT_METHOD(HRESULT, Return_NtStatusMsg)
        (__R_DIRECT_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            return wil::details::ReportFailure_NtStatusMsg<FailureType::Return>(__R_DIRECT_FN_CALL status, formatString, argList);
        }

#ifdef WIL_ENABLE_EXCEPTIONS
        __R_DIRECT_METHOD(HRESULT, Return_CaughtExceptionMsg)
        (__R_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            return wil::details::ReportFailure_CaughtExceptionMsg<FailureType::Return>(__R_DIRECT_FN_CALL formatString, argList);
        }
#endif

        //*****************************************************************************
        // Log Macros
        //*****************************************************************************

        _Post_satisfies_(return == hr) __R_DIRECT_METHOD(HRESULT, Log_Hr)(__R_DIRECT_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Log>(__R_DIRECT_FN_CALL hr);
            return hr;
        }

        _Post_satisfies_(return == err) __R_DIRECT_METHOD(DWORD, Log_Win32)(__R_DIRECT_FN_PARAMS DWORD err) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32<FailureType::Log>(__R_DIRECT_FN_CALL err);
            return err;
        }

        __R_DIRECT_METHOD(DWORD, Log_GetLastError)(__R_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            return wil::details::ReportFailure_GetLastError<FailureType::Log>(__R_DIRECT_FN_CALL_ONLY);
        }

        _Post_satisfies_(return == status) __R_DIRECT_METHOD(NTSTATUS, Log_NtStatus)(__R_DIRECT_FN_PARAMS NTSTATUS status) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatus<FailureType::Log>(__R_DIRECT_FN_CALL status);
            return status;
        }

#ifdef WIL_ENABLE_EXCEPTIONS
        __R_DIRECT_METHOD(HRESULT, Log_CaughtException)(__R_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            return wil::details::ReportFailure_CaughtException<FailureType::Log>(__R_DIRECT_FN_CALL_ONLY);
        }
#endif

        __R_INTERNAL_METHOD(_Log_Hr)(__R_INTERNAL_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Log>(__R_INTERNAL_FN_CALL hr);
        }

        __R_INTERNAL_METHOD(_Log_GetLastError)(__R_INTERNAL_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_GetLastError<FailureType::Log>(__R_INTERNAL_FN_CALL_ONLY);
        }

        __R_INTERNAL_METHOD(_Log_Win32)(__R_INTERNAL_FN_PARAMS DWORD err) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32<FailureType::Log>(__R_INTERNAL_FN_CALL err);
        }

        __R_INTERNAL_METHOD(_Log_NullAlloc)(__R_INTERNAL_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Log>(__R_INTERNAL_FN_CALL E_OUTOFMEMORY);
        }

        __R_INTERNAL_METHOD(_Log_NtStatus)(__R_INTERNAL_FN_PARAMS NTSTATUS status) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatus<FailureType::Log>(__R_INTERNAL_FN_CALL status);
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == hr) __R_CONDITIONAL_METHOD(HRESULT, Log_IfFailed)(__R_CONDITIONAL_FN_PARAMS HRESULT hr)
        {
            if (FAILED(hr))
            {
                __R_CALL_INTERNAL_METHOD(_Log_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return hr;
        }

        _Post_satisfies_(return == hr) __R_CONDITIONAL_NOINLINE_METHOD(HRESULT, Log_IfFailedWithExpected)(
            __R_CONDITIONAL_FN_PARAMS HRESULT hr, unsigned int expectedCount, ...) WI_NOEXCEPT
        {
            va_list args;
            va_start(args, expectedCount);

            if (FAILED(hr))
            {
                unsigned int expectedIndex;
                for (expectedIndex = 0; expectedIndex < expectedCount; ++expectedIndex)
                {
                    if (hr == va_arg(args, HRESULT))
                    {
                        break;
                    }
                }

                if (expectedIndex == expectedCount)
                {
                    __R_CALL_INTERNAL_METHOD(_Log_Hr)(__R_CONDITIONAL_FN_CALL hr);
                }
            }

            va_end(args);
            return hr;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == ret) __R_CONDITIONAL_METHOD(BOOL, Log_IfWin32BoolFalse)(__R_CONDITIONAL_FN_PARAMS BOOL ret)
        {
            if (!ret)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return ret;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == err) __R_CONDITIONAL_METHOD(DWORD, Log_IfWin32Error)(__R_CONDITIONAL_FN_PARAMS DWORD err)
        {
            if (FAILED_WIN32(err))
            {
                __R_CALL_INTERNAL_METHOD(_Log_Win32)(__R_CONDITIONAL_FN_CALL err);
            }
            return err;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == handle) __R_CONDITIONAL_METHOD(HANDLE, Log_IfHandleInvalid)(__R_CONDITIONAL_FN_PARAMS HANDLE handle)
        {
            if (handle == INVALID_HANDLE_VALUE)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return handle;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == handle) __R_CONDITIONAL_METHOD(HANDLE, Log_IfHandleNull)(__R_CONDITIONAL_FN_PARAMS HANDLE handle)
        {
            if (handle == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return handle;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer)
            __R_CONDITIONAL_TEMPLATE_METHOD(PointerT, Log_IfNullAlloc)(__R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_NullAlloc)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_TEMPLATE_METHOD(void, Log_IfNullAlloc)(__R_CONDITIONAL_FN_PARAMS const PointerT& pointer) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_NullAlloc)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == condition) __R_CONDITIONAL_METHOD(bool, Log_HrIf)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition)
        {
            if (condition)
            {
                __R_CALL_INTERNAL_METHOD(_Log_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return condition;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == condition)
            __R_CONDITIONAL_METHOD(bool, Log_HrIfFalse)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition)
        {
            if (!condition)
            {
                __R_CALL_INTERNAL_METHOD(_Log_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer)
            __R_CONDITIONAL_TEMPLATE_METHOD(PointerT, Log_HrIfNull)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, _Pre_maybenull_ PointerT pointer) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_TEMPLATE_METHOD(void, Log_HrIfNull)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, _In_opt_ const PointerT& pointer) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == condition) __R_CONDITIONAL_METHOD(bool, Log_GetLastErrorIf)(__R_CONDITIONAL_FN_PARAMS bool condition)
        {
            if (condition)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == condition)
            __R_CONDITIONAL_METHOD(bool, Log_GetLastErrorIfFalse)(__R_CONDITIONAL_FN_PARAMS bool condition)
        {
            if (!condition)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer)
            __R_CONDITIONAL_TEMPLATE_METHOD(PointerT, Log_GetLastErrorIfNull)(__R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_TEMPLATE_METHOD(void, Log_GetLastErrorIfNull)(__R_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Log_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == status)
            __R_CONDITIONAL_METHOD(NTSTATUS, Log_IfNtStatusFailed)(__R_CONDITIONAL_FN_PARAMS NTSTATUS status)
        {
            if (FAILED_NTSTATUS(status))
            {
                __R_CALL_INTERNAL_METHOD(_Log_NtStatus)(__R_CONDITIONAL_FN_CALL status);
            }
            return status;
        }

        _Post_satisfies_(return == hr)
            __R_DIRECT_METHOD(HRESULT, Log_HrMsg)(__R_DIRECT_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Log>(__R_DIRECT_FN_CALL hr, formatString, argList);
            return hr;
        }

        _Post_satisfies_(return == err)
            __R_DIRECT_METHOD(DWORD, Log_Win32Msg)(__R_DIRECT_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32Msg<FailureType::Log>(__R_DIRECT_FN_CALL err, formatString, argList);
            return err;
        }

        __R_DIRECT_METHOD(DWORD, Log_GetLastErrorMsg)
        (__R_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            return wil::details::ReportFailure_GetLastErrorMsg<FailureType::Log>(__R_DIRECT_FN_CALL formatString, argList);
        }

        _Post_satisfies_(return == status) __R_DIRECT_METHOD(NTSTATUS, Log_NtStatusMsg)(
            __R_DIRECT_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatusMsg<FailureType::Log>(__R_DIRECT_FN_CALL status, formatString, argList);
            return status;
        }

#ifdef WIL_ENABLE_EXCEPTIONS
        __R_DIRECT_METHOD(HRESULT, Log_CaughtExceptionMsg)
        (__R_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            return wil::details::ReportFailure_CaughtExceptionMsg<FailureType::Log>(__R_DIRECT_FN_CALL formatString, argList);
        }
#endif

        __R_INTERNAL_NOINLINE_METHOD(_Log_HrMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Log>(__R_INTERNAL_NOINLINE_FN_CALL hr, formatString, argList);
        }

        __R_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_GetLastErrorMsg<FailureType::Log>(__R_INTERNAL_NOINLINE_FN_CALL formatString, argList);
        }

        __R_INTERNAL_NOINLINE_METHOD(_Log_Win32Msg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32Msg<FailureType::Log>(__R_INTERNAL_NOINLINE_FN_CALL err, formatString, argList);
        }

        __R_INTERNAL_NOINLINE_METHOD(_Log_NullAllocMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Log>(__R_INTERNAL_NOINLINE_FN_CALL E_OUTOFMEMORY, formatString, argList);
        }

        __R_INTERNAL_NOINLINE_METHOD(_Log_NtStatusMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatusMsg<FailureType::Log>(__R_INTERNAL_NOINLINE_FN_CALL status, formatString, argList);
        }

        _Post_satisfies_(return == hr) __R_CONDITIONAL_NOINLINE_METHOD(HRESULT, Log_IfFailedMsg)(
            __R_CONDITIONAL_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (FAILED(hr))
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return hr;
        }

        _Post_satisfies_(return == ret) __R_CONDITIONAL_NOINLINE_METHOD(BOOL, Log_IfWin32BoolFalseMsg)(
            __R_CONDITIONAL_FN_PARAMS BOOL ret, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!ret)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return ret;
        }

        _Post_satisfies_(return == err) __R_CONDITIONAL_NOINLINE_METHOD(DWORD, Log_IfWin32ErrorMsg)(
            __R_CONDITIONAL_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (FAILED_WIN32(err))
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_Win32Msg)(__R_CONDITIONAL_NOINLINE_FN_CALL err, formatString, argList);
            }
            return err;
        }

        _Post_satisfies_(return == handle) __R_CONDITIONAL_NOINLINE_METHOD(HANDLE, Log_IfHandleInvalidMsg)(
            __R_CONDITIONAL_FN_PARAMS HANDLE handle, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (handle == INVALID_HANDLE_VALUE)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return handle;
        }

        _Post_satisfies_(return == handle) __R_CONDITIONAL_NOINLINE_METHOD(HANDLE, Log_IfHandleNullMsg)(
            __R_CONDITIONAL_FN_PARAMS HANDLE handle, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (handle == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return handle;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(PointerT, Log_IfNullAllocMsg)(
            __R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_NullAllocMsg)
                (__R_CONDITIONAL_NOINLINE_FN_CALL_ONLY, formatString, argList);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, Log_IfNullAllocMsg)(
            __R_CONDITIONAL_FN_PARAMS const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_NullAllocMsg)
                (__R_CONDITIONAL_NOINLINE_FN_CALL_ONLY, formatString, argList);
            }
        }

        _Post_satisfies_(return == condition) __R_CONDITIONAL_NOINLINE_METHOD(bool, Log_HrIfMsg)(
            __R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) __R_CONDITIONAL_NOINLINE_METHOD(bool, Log_HrIfFalseMsg)(
            __R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(PointerT, Log_HrIfNullMsg)(
            __R_CONDITIONAL_FN_PARAMS HRESULT hr, _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, Log_HrIfNullMsg)(
            __R_CONDITIONAL_FN_PARAMS HRESULT hr, _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
        }

        _Post_satisfies_(return == condition) __R_CONDITIONAL_NOINLINE_METHOD(bool, Log_GetLastErrorIfMsg)(
            __R_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) __R_CONDITIONAL_NOINLINE_METHOD(bool, Log_GetLastErrorIfFalseMsg)(
            __R_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(PointerT, Log_GetLastErrorIfNullMsg)(
            __R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, Log_GetLastErrorIfNullMsg)(
            __R_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
        }

        _Post_satisfies_(return == status) __R_CONDITIONAL_NOINLINE_METHOD(NTSTATUS, Log_IfNtStatusFailedMsg)(
            __R_CONDITIONAL_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (FAILED_NTSTATUS(status))
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Log_NtStatusMsg)
                (__R_CONDITIONAL_NOINLINE_FN_CALL status, formatString, argList);
            }
            return status;
        }
    } // namespace __R_NS_NAME

    namespace __RFF_NS_NAME
    {
        //*****************************************************************************
        // FailFast Macros
        //*****************************************************************************

        __RFF_DIRECT_NORET_METHOD(void, FailFast_Hr)(__RFF_DIRECT_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::FailFast>(__RFF_DIRECT_FN_CALL hr);
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_Win32)(__RFF_DIRECT_FN_PARAMS DWORD err) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Win32<FailureType::FailFast>(__RFF_DIRECT_FN_CALL err);
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_GetLastError)(__RFF_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_GetLastError<FailureType::FailFast>(__RFF_DIRECT_FN_CALL_ONLY);
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_NtStatus)(__RFF_DIRECT_FN_PARAMS NTSTATUS status) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_NtStatus<FailureType::FailFast>(__RFF_DIRECT_FN_CALL status);
        }

#ifdef WIL_ENABLE_EXCEPTIONS
        __RFF_DIRECT_NORET_METHOD(void, FailFast_CaughtException)(__RFF_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_CaughtException<FailureType::FailFast>(__RFF_DIRECT_FN_CALL_ONLY);
        }
#endif

        __RFF_INTERNAL_NORET_METHOD(_FailFast_Hr)(__RFF_INTERNAL_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::FailFast>(__RFF_INTERNAL_FN_CALL hr);
        }

        __RFF_INTERNAL_NORET_METHOD(_FailFast_GetLastError)(__RFF_INTERNAL_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_GetLastError<FailureType::FailFast>(__RFF_INTERNAL_FN_CALL_ONLY);
        }

        __RFF_INTERNAL_NORET_METHOD(_FailFast_Win32)(__RFF_INTERNAL_FN_PARAMS DWORD err) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Win32<FailureType::FailFast>(__RFF_INTERNAL_FN_CALL err);
        }

        __RFF_INTERNAL_NORET_METHOD(_FailFast_NullAlloc)(__RFF_INTERNAL_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::FailFast>(__RFF_INTERNAL_FN_CALL E_OUTOFMEMORY);
        }

        __RFF_INTERNAL_NORET_METHOD(_FailFast_NtStatus)(__RFF_INTERNAL_FN_PARAMS NTSTATUS status) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_NtStatus<FailureType::FailFast>(__RFF_INTERNAL_FN_CALL status);
        }

        _Post_satisfies_(return == hr) _When_(FAILED(hr), _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(HRESULT, FailFast_IfFailed)(__RFF_CONDITIONAL_FN_PARAMS HRESULT hr) WI_NOEXCEPT
        {
            if (FAILED(hr))
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Hr)(__RFF_CONDITIONAL_FN_CALL hr);
            }
            return hr;
        }

        _Post_satisfies_(return == ret) _When_(!ret, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(BOOL, FailFast_IfWin32BoolFalse)(__RFF_CONDITIONAL_FN_PARAMS BOOL ret) WI_NOEXCEPT
        {
            if (!ret)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return ret;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        _Post_satisfies_(return == err) _When_(FAILED_WIN32(err), _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(DWORD, FailFast_IfWin32Error)(__RFF_CONDITIONAL_FN_PARAMS DWORD err)
        {
            if (FAILED_WIN32(err))
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Win32)(__RFF_CONDITIONAL_FN_CALL err);
            }
            return err;
        }

        _Post_satisfies_(return == handle) _When_(handle == INVALID_HANDLE_VALUE, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(HANDLE, FailFast_IfHandleInvalid)(__RFF_CONDITIONAL_FN_PARAMS HANDLE handle) WI_NOEXCEPT
        {
            if (handle == INVALID_HANDLE_VALUE)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return handle;
        }

        _Post_satisfies_(return == handle) _When_(handle == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(RESULT_NORETURN_NULL HANDLE, FailFast_IfHandleNull)
        (__RFF_CONDITIONAL_FN_PARAMS HANDLE handle) WI_NOEXCEPT
        {
            if (handle == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return handle;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_IfNullAlloc)
        (__RFF_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_NullAlloc)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_TEMPLATE_METHOD(void, FailFast_IfNullAlloc)(__RFF_CONDITIONAL_FN_PARAMS const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_NullAlloc)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_HrIf)(__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition) WI_NOEXCEPT
        {
            if (condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Hr)(__RFF_CONDITIONAL_FN_CALL hr);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_HrIfFalse)(__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition) WI_NOEXCEPT
        {
            if (!condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Hr)(__RFF_CONDITIONAL_FN_CALL hr);
            }
            return condition;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_HrIfNull)
        (__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Hr)(__RFF_CONDITIONAL_FN_CALL hr);
            }
            return pointer;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_TEMPLATE_METHOD(void, FailFast_HrIfNull)(__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, _In_opt_ const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Hr)(__RFF_CONDITIONAL_FN_CALL hr);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_GetLastErrorIf)(__RFF_CONDITIONAL_FN_PARAMS bool condition) WI_NOEXCEPT
        {
            if (condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_GetLastErrorIfFalse)(__RFF_CONDITIONAL_FN_PARAMS bool condition) WI_NOEXCEPT
        {
            if (!condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_GetLastErrorIfNull)
        (__RFF_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_TEMPLATE_METHOD(void, FailFast_GetLastErrorIfNull)(__RFF_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_GetLastError)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        _Post_satisfies_(return == status) _When_(FAILED_NTSTATUS(status), _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(NTSTATUS, FailFast_IfNtStatusFailed)(__RFF_CONDITIONAL_FN_PARAMS NTSTATUS status) WI_NOEXCEPT
        {
            if (FAILED_NTSTATUS(status))
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_NtStatus)(__RFF_CONDITIONAL_FN_CALL status);
            }
            return status;
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_HrMsg)
        (__RFF_DIRECT_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::FailFast>(__RFF_DIRECT_FN_CALL hr, formatString, argList);
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_Win32Msg)
        (__RFF_DIRECT_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Win32Msg<FailureType::FailFast>(__RFF_DIRECT_FN_CALL err, formatString, argList);
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_GetLastErrorMsg)
        (__RFF_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_GetLastErrorMsg<FailureType::FailFast>(__RFF_DIRECT_FN_CALL formatString, argList);
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_NtStatusMsg)
        (__RFF_DIRECT_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_NtStatusMsg<FailureType::FailFast>(__RFF_DIRECT_FN_CALL status, formatString, argList);
        }

#ifdef WIL_ENABLE_EXCEPTIONS
        __RFF_DIRECT_NORET_METHOD(void, FailFast_CaughtExceptionMsg)
        (__RFF_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_CaughtExceptionMsg<FailureType::FailFast>(__RFF_DIRECT_FN_CALL formatString, argList);
        }
#endif

        __RFF_INTERNAL_NOINLINE_NORET_METHOD(_FailFast_HrMsg)
        (__RFF_INTERNAL_NOINLINE_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::FailFast>(__RFF_INTERNAL_NOINLINE_FN_CALL hr, formatString, argList);
        }

        __RFF_INTERNAL_NOINLINE_NORET_METHOD(_FailFast_GetLastErrorMsg)
        (__RFF_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_GetLastErrorMsg<FailureType::FailFast>(__RFF_INTERNAL_NOINLINE_FN_CALL formatString, argList);
        }

        __RFF_INTERNAL_NOINLINE_NORET_METHOD(_FailFast_Win32Msg)
        (__RFF_INTERNAL_NOINLINE_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Win32Msg<FailureType::FailFast>(__RFF_INTERNAL_NOINLINE_FN_CALL err, formatString, argList);
        }

        __RFF_INTERNAL_NOINLINE_NORET_METHOD(_FailFast_NullAllocMsg)
        (__RFF_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::FailFast>(__RFF_INTERNAL_NOINLINE_FN_CALL E_OUTOFMEMORY, formatString, argList);
        }

        __RFF_INTERNAL_NOINLINE_NORET_METHOD(_FailFast_NtStatusMsg)
        (__RFF_INTERNAL_NOINLINE_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_NtStatusMsg<FailureType::FailFast>(__RFF_INTERNAL_NOINLINE_FN_CALL status, formatString, argList);
        }

        _Post_satisfies_(return == hr) _When_(FAILED(hr), _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(HRESULT, FailFast_IfFailedMsg)
        (__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (FAILED(hr))
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_HrMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return hr;
        }

        _Post_satisfies_(return == ret) _When_(!ret, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(BOOL, FailFast_IfWin32BoolFalseMsg)
        (__RFF_CONDITIONAL_FN_PARAMS BOOL ret, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!ret)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return ret;
        }

        _Post_satisfies_(return == err) _When_(FAILED_WIN32(err), _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(DWORD, FailFast_IfWin32ErrorMsg)
        (__RFF_CONDITIONAL_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (FAILED_WIN32(err))
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_Win32Msg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL err, formatString, argList);
            }
            return err;
        }

        _Post_satisfies_(return == handle) _When_(handle == INVALID_HANDLE_VALUE, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(HANDLE, FailFast_IfHandleInvalidMsg)
        (__RFF_CONDITIONAL_FN_PARAMS HANDLE handle, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (handle == INVALID_HANDLE_VALUE)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return handle;
        }

        _Post_satisfies_(return == handle) _When_(handle == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(RESULT_NORETURN_NULL HANDLE, FailFast_IfHandleNullMsg)
        (__RFF_CONDITIONAL_FN_PARAMS HANDLE handle, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (handle == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return handle;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_IfNullAllocMsg)
        (__RFF_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_NullAllocMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL_ONLY, formatString, argList);
            }
            return pointer;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, FailFast_IfNullAllocMsg)(
            __RFF_CONDITIONAL_FN_PARAMS const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_NullAllocMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL_ONLY, formatString, argList);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(bool, FailFast_HrIfMsg)
        (__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_HrMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(bool, FailFast_HrIfFalseMsg)
        (__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_HrMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return condition;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_HrIfNullMsg)
        (__RFF_CONDITIONAL_FN_PARAMS HRESULT hr, _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_HrMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return pointer;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, FailFast_HrIfNullMsg)(
            __RFF_CONDITIONAL_FN_PARAMS HRESULT hr, _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_HrMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(bool, FailFast_GetLastErrorIfMsg)
        (__RFF_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(bool, FailFast_GetLastErrorIfFalseMsg)
        (__RFF_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_GetLastErrorIfNullMsg)
        (__RFF_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return pointer;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, FailFast_GetLastErrorIfNullMsg)(
            __RFF_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_GetLastErrorMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
        }

        _Post_satisfies_(return == status) _When_(FAILED_NTSTATUS(status), _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(NTSTATUS, FailFast_IfNtStatusFailedMsg)
        (__RFF_CONDITIONAL_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (FAILED_NTSTATUS(status))
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_NtStatusMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL status, formatString, argList);
            }
            return status;
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_Unexpected)(__RFF_DIRECT_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::FailFast>(__RFF_DIRECT_FN_CALL E_UNEXPECTED);
        }

        __RFF_INTERNAL_NORET_METHOD(_FailFast_Unexpected)(__RFF_INTERNAL_FN_PARAMS_ONLY) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::FailFast>(__RFF_INTERNAL_FN_CALL E_UNEXPECTED);
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_If)(__RFF_CONDITIONAL_FN_PARAMS bool condition) WI_NOEXCEPT
        {
            if (condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Unexpected)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFast_IfFalse)(__RFF_CONDITIONAL_FN_PARAMS bool condition) WI_NOEXCEPT
        {
            if (!condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Unexpected)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        __WI_SUPPRESS_NULLPTR_ANALYSIS _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_IfNull)
        (__RFF_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Unexpected)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __WI_SUPPRESS_NULLPTR_ANALYSIS __RFF_CONDITIONAL_TEMPLATE_METHOD(void, FailFast_IfNull)(
            __RFF_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFast_Unexpected)(__RFF_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        __RFF_DIRECT_NORET_METHOD(void, FailFast_UnexpectedMsg)
        (__RFF_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            va_list argList;
            va_start(argList, formatString);
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::FailFast>(__RFF_DIRECT_FN_CALL E_UNEXPECTED, formatString, argList);
        }

        __RFF_INTERNAL_NOINLINE_NORET_METHOD(_FailFast_UnexpectedMsg)
        (__RFF_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList) WI_NOEXCEPT
        {
            __RFF_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::FailFast>(__RFF_INTERNAL_NOINLINE_FN_CALL E_UNEXPECTED, formatString, argList);
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(bool, FailFast_IfMsg)
        (__RFF_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_UnexpectedMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_METHOD(bool, FailFast_IfFalseMsg)
        (__RFF_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_UnexpectedMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFast_IfNullMsg)
        (__RFF_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_UnexpectedMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return pointer;
        }

        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, FailFast_IfNullMsg)(
            __RFF_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...) WI_NOEXCEPT
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __RFF_CALL_INTERNAL_NOINLINE_METHOD(_FailFast_UnexpectedMsg)
                (__RFF_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
        }

        //*****************************************************************************
        // FailFast Immediate Macros
        //*****************************************************************************

        __RFF_DIRECT_NORET_METHOD(void, FailFastImmediate_Unexpected)() WI_NOEXCEPT
        {
            __fastfail(FAST_FAIL_FATAL_APP_EXIT);
        }

        __RFF_INTERNAL_NORET_METHOD(_FailFastImmediate_Unexpected)() WI_NOEXCEPT
        {
            __fastfail(FAST_FAIL_FATAL_APP_EXIT);
        }

        _Post_satisfies_(return == hr) _When_(FAILED(hr), _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(HRESULT, FailFastImmediate_IfFailed)(HRESULT hr) WI_NOEXCEPT
        {
            if (FAILED(hr))
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFastImmediate_Unexpected)();
            }
            return hr;
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFastImmediate_If)(bool condition) WI_NOEXCEPT
        {
            if (condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFastImmediate_Unexpected)();
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(bool, FailFastImmediate_IfFalse)(bool condition) WI_NOEXCEPT
        {
            if (!condition)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFastImmediate_Unexpected)();
            }
            return condition;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __RFF_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, FailFastImmediate_IfNull)
        (_Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFastImmediate_Unexpected)();
            }
            return pointer;
        }

        // Should be decorated WI_NOEXCEPT, but conflicts with forceinline.
        template <__RFF_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __RFF_CONDITIONAL_TEMPLATE_METHOD(void, FailFastImmediate_IfNull)(_In_opt_ const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFastImmediate_Unexpected)();
            }
        }

        _Post_satisfies_(return == status) _When_(FAILED_NTSTATUS(status), _Analysis_noreturn_)
        __RFF_CONDITIONAL_METHOD(NTSTATUS, FailFastImmediate_IfNtStatusFailed)(NTSTATUS status) WI_NOEXCEPT
        {
            if (FAILED_NTSTATUS(status))
            {
                __RFF_CALL_INTERNAL_METHOD(_FailFastImmediate_Unexpected)();
            }
            return status;
        }
    } // namespace __RFF_NS_NAME

    namespace __R_NS_NAME
    {
        //*****************************************************************************
        // Exception Macros
        //*****************************************************************************

#ifdef WIL_ENABLE_EXCEPTIONS
        __R_DIRECT_NORET_METHOD(void, Throw_Hr)(__R_DIRECT_FN_PARAMS HRESULT hr)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Exception>(__R_DIRECT_FN_CALL hr);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_Win32)(__R_DIRECT_FN_PARAMS DWORD err)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32<FailureType::Exception>(__R_DIRECT_FN_CALL err);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_GetLastError)(__R_DIRECT_FN_PARAMS_ONLY)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_GetLastError<FailureType::Exception>(__R_DIRECT_FN_CALL_ONLY);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_NtStatus)(__R_DIRECT_FN_PARAMS NTSTATUS status)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatus<FailureType::Exception>(__R_DIRECT_FN_CALL status);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_CaughtException)(__R_DIRECT_FN_PARAMS_ONLY)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_CaughtException<FailureType::Exception>(__R_DIRECT_FN_CALL_ONLY);
        }

        __R_INTERNAL_NORET_METHOD(_Throw_Hr)(__R_INTERNAL_FN_PARAMS HRESULT hr)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Exception>(__R_INTERNAL_FN_CALL hr);
        }

        __R_INTERNAL_NORET_METHOD(_Throw_GetLastError)(__R_INTERNAL_FN_PARAMS_ONLY)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_GetLastError<FailureType::Exception>(__R_INTERNAL_FN_CALL_ONLY);
        }

        __R_INTERNAL_NORET_METHOD(_Throw_Win32)(__R_INTERNAL_FN_PARAMS DWORD err)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32<FailureType::Exception>(__R_INTERNAL_FN_CALL err);
        }

        __R_INTERNAL_NORET_METHOD(_Throw_NullAlloc)(__R_INTERNAL_FN_PARAMS_ONLY)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Hr<FailureType::Exception>(__R_INTERNAL_FN_CALL E_OUTOFMEMORY);
        }

        __R_INTERNAL_NORET_METHOD(_Throw_NtStatus)(__R_INTERNAL_FN_PARAMS NTSTATUS status)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatus<FailureType::Exception>(__R_INTERNAL_FN_CALL status);
        }

        _Post_satisfies_(return == hr) _When_(FAILED(hr), _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(HRESULT, Throw_IfFailed)(__R_CONDITIONAL_FN_PARAMS HRESULT hr)
        {
            if (FAILED(hr))
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return hr;
        }

        _Post_satisfies_(return == ret) _When_(!ret, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(BOOL, Throw_IfWin32BoolFalse)(__R_CONDITIONAL_FN_PARAMS BOOL ret)
        {
            if (!ret)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return ret;
        }

        _Post_satisfies_(return == err) _When_(FAILED_WIN32(err), _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(DWORD, Throw_IfWin32Error)(__R_CONDITIONAL_FN_PARAMS DWORD err)
        {
            if (FAILED_WIN32(err))
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Win32)(__R_CONDITIONAL_FN_CALL err);
            }
            return err;
        }

        _Post_satisfies_(return == handle) _When_(handle == INVALID_HANDLE_VALUE, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(HANDLE, Throw_IfHandleInvalid)(__R_CONDITIONAL_FN_PARAMS HANDLE handle)
        {
            if (handle == INVALID_HANDLE_VALUE)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return handle;
        }

        _Post_satisfies_(return == handle) _When_(handle == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(RESULT_NORETURN_NULL HANDLE, Throw_IfHandleNull)(__R_CONDITIONAL_FN_PARAMS HANDLE handle)
        {
            if (handle == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return handle;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, Throw_IfNullAlloc)
        (__R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_NullAlloc)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_TEMPLATE_METHOD(void, Throw_IfNullAlloc)(__R_CONDITIONAL_FN_PARAMS const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_NullAlloc)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(bool, Throw_HrIf)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition)
        {
            if (condition)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(bool, Throw_HrIfFalse)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition)
        {
            if (!condition)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, Throw_HrIfNull)
        (__R_CONDITIONAL_FN_PARAMS HRESULT hr, _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_TEMPLATE_METHOD(void, Throw_HrIfNull)(__R_CONDITIONAL_FN_PARAMS HRESULT hr, _In_opt_ const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Hr)(__R_CONDITIONAL_FN_CALL hr);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(bool, Throw_Win32If)(__R_CONDITIONAL_FN_PARAMS DWORD err, bool condition)
        {
            if (condition)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_Win32)(__R_CONDITIONAL_FN_CALL err);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(bool, Throw_GetLastErrorIf)(__R_CONDITIONAL_FN_PARAMS bool condition)
        {
            if (condition)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(bool, Throw_GetLastErrorIfFalse)(__R_CONDITIONAL_FN_PARAMS bool condition)
        {
            if (!condition)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, Throw_GetLastErrorIfNull)
        (__R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer)
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __R_CONDITIONAL_TEMPLATE_METHOD(void, Throw_GetLastErrorIfNull)(__R_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer)
        {
            if (pointer == nullptr)
            {
                __R_CALL_INTERNAL_METHOD(_Throw_GetLastError)(__R_CONDITIONAL_FN_CALL_ONLY);
            }
        }

        _Post_satisfies_(return == status) _When_(FAILED_NTSTATUS(status), _Analysis_noreturn_)
        __R_CONDITIONAL_METHOD(NTSTATUS, Throw_IfNtStatusFailed)(__R_CONDITIONAL_FN_PARAMS NTSTATUS status)
        {
            if (FAILED_NTSTATUS(status))
            {
                __R_CALL_INTERNAL_METHOD(_Throw_NtStatus)(__R_CONDITIONAL_FN_CALL status);
            }
            return status;
        }

        __R_DIRECT_NORET_METHOD(void, Throw_HrMsg)
        (__R_DIRECT_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...)
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Exception>(__R_DIRECT_FN_CALL hr, formatString, argList);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_Win32Msg)
        (__R_DIRECT_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...)
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32Msg<FailureType::Exception>(__R_DIRECT_FN_CALL err, formatString, argList);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_GetLastErrorMsg)(__R_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...)
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_GetLastErrorMsg<FailureType::Exception>(__R_DIRECT_FN_CALL formatString, argList);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_NtStatusMsg)
        (__R_DIRECT_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...)
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatusMsg<FailureType::Exception>(__R_DIRECT_FN_CALL status, formatString, argList);
        }

        __R_DIRECT_NORET_METHOD(void, Throw_CaughtExceptionMsg)
        (__R_DIRECT_FN_PARAMS _Printf_format_string_ PCSTR formatString, ...)
        {
            va_list argList;
            va_start(argList, formatString);
            __R_FN_LOCALS;
            wil::details::ReportFailure_CaughtExceptionMsg<FailureType::Exception>(__R_DIRECT_FN_CALL formatString, argList);
        }

        __R_INTERNAL_NOINLINE_NORET_METHOD(_Throw_HrMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, va_list argList)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Exception>(__R_INTERNAL_NOINLINE_FN_CALL hr, formatString, argList);
        }

        __R_INTERNAL_NOINLINE_NORET_METHOD(_Throw_GetLastErrorMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_GetLastErrorMsg<FailureType::Exception>(__R_INTERNAL_NOINLINE_FN_CALL formatString, argList);
        }

        __R_INTERNAL_NOINLINE_NORET_METHOD(_Throw_Win32Msg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, va_list argList)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_Win32Msg<FailureType::Exception>(__R_INTERNAL_NOINLINE_FN_CALL err, formatString, argList);
        }

        __R_INTERNAL_NOINLINE_NORET_METHOD(_Throw_NullAllocMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS _Printf_format_string_ PCSTR formatString, va_list argList)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_HrMsg<FailureType::Exception>(__R_INTERNAL_NOINLINE_FN_CALL E_OUTOFMEMORY, formatString, argList);
        }

        __R_INTERNAL_NOINLINE_NORET_METHOD(_Throw_NtStatusMsg)
        (__R_INTERNAL_NOINLINE_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, va_list argList)
        {
            __R_FN_LOCALS;
            wil::details::ReportFailure_NtStatusMsg<FailureType::Exception>(__R_INTERNAL_NOINLINE_FN_CALL status, formatString, argList);
        }

        _Post_satisfies_(return == hr) _When_(FAILED(hr), _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(HRESULT, Throw_IfFailedMsg)
        (__R_CONDITIONAL_FN_PARAMS HRESULT hr, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (FAILED(hr))
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return hr;
        }

        _Post_satisfies_(return == ret) _When_(!ret, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(BOOL, Throw_IfWin32BoolFalseMsg)
        (__R_CONDITIONAL_FN_PARAMS BOOL ret, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (!ret)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return ret;
        }

        _Post_satisfies_(return == err) _When_(FAILED_WIN32(err), _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(DWORD, Throw_IfWin32ErrorMsg)
        (__R_CONDITIONAL_FN_PARAMS DWORD err, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (FAILED_WIN32(err))
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_Win32Msg)(__R_CONDITIONAL_NOINLINE_FN_CALL err, formatString, argList);
            }
            return err;
        }

        _Post_satisfies_(return == handle) _When_(handle == INVALID_HANDLE_VALUE, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(HANDLE, Throw_IfHandleInvalidMsg)
        (__R_CONDITIONAL_FN_PARAMS HANDLE handle, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (handle == INVALID_HANDLE_VALUE)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return handle;
        }

        _Post_satisfies_(return == handle) _When_(handle == 0, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(RESULT_NORETURN_NULL HANDLE, Throw_IfHandleNullMsg)
        (__R_CONDITIONAL_FN_PARAMS HANDLE handle, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (handle == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return handle;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, Throw_IfNullAllocMsg)
        (__R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_NullAllocMsg)
                (__R_CONDITIONAL_NOINLINE_FN_CALL_ONLY, formatString, argList);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __WI_SUPPRESS_NULLPTR_ANALYSIS _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, Throw_IfNullAllocMsg)
        (__R_CONDITIONAL_FN_PARAMS const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_NullAllocMsg)
                (__R_CONDITIONAL_NOINLINE_FN_CALL_ONLY, formatString, argList);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(bool, Throw_HrIfMsg)
        (__R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(bool, Throw_HrIfFalseMsg)
        (__R_CONDITIONAL_FN_PARAMS HRESULT hr, bool condition, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        __WI_SUPPRESS_NULLPTR_ANALYSIS _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, Throw_HrIfNullMsg)
        (__R_CONDITIONAL_FN_PARAMS HRESULT hr, _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __WI_SUPPRESS_NULLPTR_ANALYSIS _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, Throw_HrIfNullMsg)
        (__R_CONDITIONAL_FN_PARAMS HRESULT hr, _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_HrMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL hr, formatString, argList);
            }
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(bool, Throw_Win32IfMsg)
        (__R_CONDITIONAL_FN_PARAMS DWORD err, bool condition, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_Win32Msg)(__R_CONDITIONAL_NOINLINE_FN_CALL err, formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(condition, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(bool, Throw_GetLastErrorIfMsg)
        (__R_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        _Post_satisfies_(return == condition) _When_(!condition, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(bool, Throw_GetLastErrorIfFalseMsg)
        (__R_CONDITIONAL_FN_PARAMS bool condition, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (!condition)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return condition;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_NOT_CLASS(PointerT)>
        _Post_satisfies_(return == pointer) _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(RESULT_NORETURN_NULL PointerT, Throw_GetLastErrorIfNullMsg)
        (__R_CONDITIONAL_FN_PARAMS _Pre_maybenull_ PointerT pointer, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
            return pointer;
        }

        template <__R_CONDITIONAL_PARTIAL_TEMPLATE typename PointerT, __R_ENABLE_IF_IS_CLASS(PointerT)>
        __WI_SUPPRESS_NULLPTR_ANALYSIS _When_(pointer == nullptr, _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_TEMPLATE_METHOD(void, Throw_GetLastErrorIfNullMsg)
        (__R_CONDITIONAL_FN_PARAMS _In_opt_ const PointerT& pointer, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (pointer == nullptr)
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_GetLastErrorMsg)(__R_CONDITIONAL_NOINLINE_FN_CALL formatString, argList);
            }
        }

        _Post_satisfies_(return == status) _When_(FAILED_NTSTATUS(status), _Analysis_noreturn_)
        __R_CONDITIONAL_NOINLINE_METHOD(NTSTATUS, Throw_IfNtStatusFailedMsg)
        (__R_CONDITIONAL_FN_PARAMS NTSTATUS status, _Printf_format_string_ PCSTR formatString, ...)
        {
            if (FAILED_NTSTATUS(status))
            {
                va_list argList;
                va_start(argList, formatString);
                __R_CALL_INTERNAL_NOINLINE_METHOD(_Throw_NtStatusMsg)
                (__R_CONDITIONAL_NOINLINE_FN_CALL status, formatString, argList);
            }
            return status;
        }
#endif // WIL_ENABLE_EXCEPTIONS

    } // namespace __R_NS_NAME
} // namespace details
/// @endcond

//*****************************************************************************
// Error Handling Policies to switch between error-handling style
//*****************************************************************************
// The following policies are used as template policies for components that can support exception, fail-fast, and
// error-code based modes.

// Use for classes which should return HRESULTs as their error-handling policy
// Intentionally removed logging from this policy as logging is more useful at the caller.
struct err_returncode_policy
{
    using result = HRESULT;

    __forceinline static HRESULT Win32BOOL(BOOL fReturn)
    {
        RETURN_IF_WIN32_BOOL_FALSE_EXPECTED(fReturn);
        return S_OK;
    }
    __forceinline static HRESULT Win32Handle(HANDLE handleIn, _Out_ HANDLE* handleOut)
    {
        *handleOut = handleIn;
        RETURN_LAST_ERROR_IF_NULL_EXPECTED(handleIn);
        return S_OK;
    }
    _Post_satisfies_(return == hr) __forceinline static HRESULT HResult(HRESULT hr)
    {
        return hr;
    }
    __forceinline static HRESULT LastError()
    {
        return wil::details::GetLastErrorFailHr();
    }
    __forceinline static HRESULT LastErrorIfFalse(bool condition)
    {
        RETURN_LAST_ERROR_IF_EXPECTED(!condition);
        return S_OK;
    }
    _Post_satisfies_(return == S_OK) __forceinline static HRESULT OK()
    {
        return S_OK;
    }
};

// Use for classes which fail-fast on errors
struct err_failfast_policy
{
    typedef _Return_type_success_(true) void result;
    __forceinline static result Win32BOOL(BOOL fReturn)
    {
        FAIL_FAST_IF_WIN32_BOOL_FALSE(fReturn);
    }
    __forceinline static result Win32Handle(HANDLE handleIn, _Out_ HANDLE* handleOut)
    {
        *handleOut = handleIn;
        FAIL_FAST_LAST_ERROR_IF_NULL(handleIn);
    }
    _When_(FAILED(hr), _Analysis_noreturn_)
    __forceinline static result HResult(HRESULT hr)
    {
        FAIL_FAST_IF_FAILED(hr);
    }
    __forceinline static result LastError()
    {
        FAIL_FAST_LAST_ERROR();
    }
    __forceinline static result LastErrorIfFalse(bool condition)
    {
        if (!condition)
        {
            FAIL_FAST_LAST_ERROR();
        }
    }
    __forceinline static result OK()
    {
    }
};

#ifdef WIL_ENABLE_EXCEPTIONS
// Use for classes which should return through exceptions as their error-handling policy
struct err_exception_policy
{
    typedef _Return_type_success_(true) void result;
    __forceinline static result Win32BOOL(BOOL fReturn)
    {
        THROW_IF_WIN32_BOOL_FALSE(fReturn);
    }
    __forceinline static result Win32Handle(HANDLE handleIn, _Out_ HANDLE* handleOut)
    {
        *handleOut = handleIn;
        THROW_LAST_ERROR_IF_NULL(handleIn);
    }
    _When_(FAILED(hr), _Analysis_noreturn_)
    __forceinline static result HResult(HRESULT hr)
    {
        THROW_IF_FAILED(hr);
    }
    __forceinline static result LastError()
    {
        THROW_LAST_ERROR();
    }
    __forceinline static result LastErrorIfFalse(bool condition)
    {
        if (!condition)
        {
            THROW_LAST_ERROR();
        }
    }
    __forceinline static result OK()
    {
    }
};
#else
// NOTE: A lot of types use 'err_exception_policy' as a default template argument and therefore it must be defined
// (MSVC is permissive about this, but other compilers are not). This will still cause compilation errors at
// template instantiation time since this type lacks required member functions. An alternative would be to have some
// 'default_err_policy' alias that would be something like 'err_failfast_policy' when exceptions are not available,
// but that may have unexpected side effects when compiling code that expects to be using exceptions
struct err_exception_policy
{
};
#endif

} // namespace wil

#pragma warning(pop)

#endif // defined(__cplusplus) && !defined(__WIL_MIN_KERNEL) && !defined(WIL_KERNEL_MODE)
#endif // __WIL_RESULTMACROS_INCLUDED
