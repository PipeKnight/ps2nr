/inline long GetCurrentErrorSequenceId()
{
    auto data = details_abi::GetThreadLocalData();
    if (data)
    {
        // someone is interested -- make sure we can store errors
        data->EnsureAllocated();
        return *data->failureSequenceId;
    }

    return 0;
}

/** Caches failure information for later retrieval from GetLastError.
Most people will never need to do this explicitly as failure information is automatically made available per-thread across a
process when errors are encountered naturally through the WIL macros. */
inline void SetLastError(const wil::FailureInfo& info)
{
    static volatile unsigned int lastThread = 0;
    auto threadId = ::GetCurrentThreadId();
    if (lastThread != threadId)
    {
        static volatile long depth = 0;
        if (::InterlockedIncrementNoFence(&depth) < 4)
        {
            lastThread = threadId;
            auto data = details_abi::GetThreadLocalData(false); // false = avoids allocation if not already present
            if (data)
            {
                data->SetLastError(info);
            }
            lastThread = 0;
        }
        ::InterlockedDecrementNoFence(&depth);
    }
}

/** Retrieves failure information for the current thread with the given filters.
This API can be used to retrieve information about the last WIL failure that occurred on the current thread.
This error crosses DLL boundaries as long as the error occurred in the current process.  Passing a minSequenceId
restricts the error returned to one that occurred after the given sequence ID.  Passing matchRequirement also filters
the returned result to the given error code. */
inline bool GetLastError(_Inout_ wil::FailureInfo& info, unsigned int minSequenceId = 0, HRESULT matchRequirement = S_OK)
{
    auto data = details_abi::GetThreadLocalData(false); // false = avoids allocation if not already present
    if (data)
    {
        return data->GetLastError(info, minSequenceId, matchRequirement);
    }
    return false;
}

/** Retrieves failure information when within a catch block for the current thread with the given filters.
When unable to retrieve the exception information (when WIL hasn't yet seen it), this will attempt (best effort) to
discover information about the exception and will attribute that information to the given DiagnosticsInfo position.
See GetLastError for capabilities and filtering. */
inline __declspec(noinline) bool GetCaughtExceptionError(
    _Inout_ wil::FailureInfo& info, unsigned int minSequenceId = 0, const DiagnosticsInfo* diagnostics = nullptr, HRESULT matchRequirement = S_OK)
{
    auto data = details_abi::GetThreadLocalData();
    if (data)
    {
        return data->GetCaughtExceptionError(info, minSequenceId, diagnostics, matchRequirement, _ReturnAddress());
    }
    return false;
}

/** Use this class to manage retrieval of information about an error occurring in the requested code.
Construction of this class sets a point in time after which you can use the GetLastError class method to retrieve
the origination of the last error that occurred on this thread since the class was created. */
class ThreadErrorContext
{
public:
    ThreadErrorContext() : m_data(details_abi::GetThreadLocalData())
    {
        if (m_data)
        {
            m_sequenceIdLast = m_data->latestSubscribedFailureSequenceId;
            m_sequenceIdStart = *m_data->failureSequenceId;
            m_data->latestSubscribedFailureSequenceId = m_sequenceIdStart;
        }
    }

    ~ThreadErrorContext()
    {
        if (m_data)
        {
            m_data->latestSubscribedFailureSequenceId = m_sequenceIdLast;
        }
    }

    /** Retrieves the origination of the last error that occurred since this class was constructed.
    The optional parameter allows the failure information returned to be filtered to a specific
    result. */
    bool GetLastError(FailureInfo& info, HRESULT matchRequirement = S_OK)
    {
        if (m_data)
        {
            return m_data->GetLastError(info, m_sequenceIdStart, matchRequirement);
        }
        return false;
    }

    /** Retrieves the origin of the current exception (within a catch block) since this class was constructed.
    See @ref GetCaughtExceptionError for more information */
    __declspec(noinline) bool GetCaughtExceptionError(
        _Inout_ wil::FailureInfo& info, const DiagnosticsInfo* diagnostics = nullptr, HRESULT matchRequirement = S_OK)
    {
        if (m_data)
        {
            return m_data->GetCaughtExceptionError(info, m_sequenceIdStart, diagnostics, matchRequirement, _ReturnAddress());
        }
        return false;
    }

private:
    details_abi::ThreadLocalData* m_data;
    unsigned long m_sequenceIdStart{};
    unsigned long m_sequenceIdLast{};
};

enum class WilInitializeCommand
{
    Create,
    Destroy,
};

/// @cond
namespace details
{
    struct IFailureCallback
    {
        virtual bool NotifyFailure(FailureInfo const& failure) WI_NOEXCEPT = 0;
    };

    class ThreadFailureCallbackHolder;

    __declspec(selectany) details_abi::ThreadLocalStorage<ThreadFailureCallbackHolder*>* g_pThreadFailureCallbacks = nullptr;

    class ThreadFailureCallbackHolder
    {
    public:
        ThreadFailureCallbackHolder(
            _In_opt_ IFailureCallback* pCallbackParam, _In_opt_ CallContextInfo* pCallContext = nullptr, bool watchNow = true) WI_NOEXCEPT
            : m_ppThreadList(nullptr),
              m_pCallback(pCallbackParam),
              m_pNext(nullptr),
              m_threadId(0),
              m_pCallContext(pCallContext)
        {
            if (watchNow)
            {
                StartWatching();
            }
        }

        ThreadFailureCallbackHolder(ThreadFailureCallbackHolder&& other) WI_NOEXCEPT : m_ppThreadList(nullptr),
                                                                                       m_pCallback(other.m_pCallback),
                                                                                       m_pNext(nullptr),
                                                                                       m_threadId(0),
                                                                                       m_pCallContext(other.m_pCallContext)
        {
            if (other.m_threadId != 0)
            {
                other.StopWatching();
                StartWatching();
            }
        }

        ~ThreadFailureCallbackHolder() WI_NOEXCEPT
        {
            if (m_threadId != 0)
            {
                StopWatching();
            }
        }

        void SetCallContext(_In_opt_ CallContextInfo* pCallContext)
        {
            m_pCallContext = pCallContext;
        }

        CallContextInfo* CallContextInfo()
        {
            return m_pCallContext;
        }

        void StartWatching()
        {
            // out-of balance Start/Stop calls?
            __FAIL_FAST_IMMEDIATE_ASSERT__(m_threadId == 0);

            m_ppThreadList = g_pThreadFailureCallbacks ? g_pThreadFailureCallbacks->GetLocal(true)
                                                       : nullptr; // true = allocate thread list if missing
            if (m_ppThreadList)
            {
                m_pNext = *m_ppThreadList;
                *m_ppThreadList = this;
                m_threadId = ::GetCurrentThreadId();
            }
        }

        void StopWatching()
        {
            if (m_threadId != ::GetCurrentThreadId())
            {
                // The thread-specific failure holder cannot be stopped on a different thread than it was started on or the
                // internal book-keeping list will be corrupted.  To fix this change the telemetry pattern in the calling code
                // to match one of the patterns available here:
                //    https://microsoft.sharepoint.com/teams/osg_development/Shared%20Documents/Windows%20TraceLogging%20Helpers.docx

                WI_USAGE_ERROR("MEMORY CORRUPTION: Calling code is leaking an activity thread-watcher and releasing it on another thread");
            }

            m_threadId = 0;

            while (*m_ppThreadList != nullptr)
            {
                if (*m_ppThreadList == this)
                {
                    *m_ppThreadList = m_pNext;
                    break;
                }
                m_ppThreadList = &((*m_ppThreadList)->m_pNext);
            }
            m_ppThreadList = nullptr;
        }

        WI_NODISCARD bool IsWatching() const
        {
            return (m_threadId != 0);
        }

        void SetWatching(bool shouldWatch)
        {
            if (shouldWatch && !IsWatching())
            {
                StartWatching();
            }
            else if (!shouldWatch && IsWatching())
            {
                StopWatching();
            }
        }

        static bool GetThreadContext(
            _Inout_ FailureInfo* pFailure,
            _In_opt_ ThreadFailureCallbackHolder* pCallback,
            _Out_writes_(callContextStringLength) _Post_z_ PSTR callContextString,
            _Pre_satisfies_(callContextStringLength > 0) size_t callContextStringLength)
        {
            *callContextString = '\0';
            bool foundContext = false;
            if (pCallback != nullptr)
            {
                foundContext = GetThreadContext(pFailure, pCallback->m_pNext, callContextString, callContextStringLength);

                if (pCallback->m_pCallContext != nullptr)
                {
                    auto& context = *pCallback->m_pCallContext;

                    // We generate the next telemetry ID only when we've found an error (avoid always incrementing)
                    if (context.contextId == 0)
                    {
                        context.contextId = ::InterlockedIncrementNoFence(&s_telemetryId);
                    }

                    if (pFailure->callContextOriginating.contextId == 0)
                    {
                        pFailure->callContextOriginating = context;
                    }

                    pFailure->callContextCurrent = context;

                    auto callContextStringEnd = callContextString + callContextStringLength;
                    callContextString += strlen(callContextString);

                    if ((callContextStringEnd - callContextString) > 2) // room for at least the slash + null
                    {
                        *callContextString++ = '\\';
                        auto nameSizeBytes = strlen(context.contextName) + 1;
                        size_t remainingBytes = static_cast<size_t>(callContextStringEnd - callContextString);
                        auto copyBytes = (nameSizeBytes < remainingBytes) ? nameSizeBytes : remainingBytes;
                        memcpy_s(callContextString, remainingBytes, context.contextName, copyBytes);
                        *(callContextString + (copyBytes - 1)) = '\0';
                    }

                    return true;
                }
            }
            return foundContext;
        }

        static void GetContextAndNotifyFailure(
            _Inout_ FailureInfo* pFailure,
            _Out_writes_(callContextStringLength) _Post_z_ PSTR callContextString,
            _Pre_satisfies_(callContextStringLength > 0) size_t callContextStringLength) WI_NOEXCEPT
        {
            *callContextString = '\0';
            bool reportedTelemetry = false;

            ThreadFailureCallbackHolder** ppListeners = g_pThreadFailureCallbacks ? g_pThreadFailureCallbacks->GetLocal() : nullptr;
            if ((ppListeners != nullptr) && (*ppListeners != nullptr))
            {
                callContextString[0] = '\0';
                if (GetThreadContext(pFailure, *ppListeners, callContextString, callContextStringLength))
                {
                    pFailure->pszCallContext = callContextString;
                }

                auto pNode = *ppListeners;
                do
                {
                    reportedTelemetry |= pNode->m_pCallback->NotifyFailure(*pFailure);
                    pNode = pNode->m_pNext;
                } while (pNode != nullptr);
            }

            if (g_pfnTelemetryCallback != nullptr)
            {
                // If the telemetry was requested to be suppressed,
                // pretend like it has already been reported to the fallback callback
                g_pfnTelemetryCallback(reportedTelemetry || WI_IsFlagSet(pFailure->flags, FailureFlags::RequestSuppressTelemetry), *pFailure);
            }
        }

        ThreadFailureCallbackHolder(ThreadFailureCallbackHolder const&) = delete;
        ThreadFailureCallbackHolder& operator=(ThreadFailureCallbackHolder const&) = delete;

    private:
        static long volatile s_telemetryId;

        ThreadFailureCallbackHolder** m_ppThreadList;
        IFailureCallback* m_pCallback;
        ThreadFailureCallbackHolder* m_pNext;
        DWORD m_threadId;
        wil::CallContextInfo* m_pCallContext;
    };

    __declspec(selectany) long volatile ThreadFailureCallbackHolder::s_telemetryId = 1;

    template <typename TLambda>
    class ThreadFailureCallbackFn final : public IFailureCallback
    {
    public:
        explicit ThreadFailureCallbackFn(_In_opt_ CallContextInfo* pContext, _Inout_ TLambda&& errorFunction) WI_NOEXCEPT
            : m_errorFunction(wistd::move(errorFunction)),
              m_callbackHolder(this, pContext)
        {
        }

        ThreadFailureCallbackFn(_Inout_ ThreadFailureCallbackFn&& other) WI_NOEXCEPT
            : m_errorFunction(wistd::move(other.m_errorFunction)),
              m_callbackHolder(this, other.m_callbackHolder.CallContextInfo())
        {
        }

        bool NotifyFailure(FailureInfo const& failure) WI_NOEXCEPT override
        {
            return m_errorFunction(failure);
        }

    private:
        ThreadFailureCallbackFn(_In_ ThreadFailureCallbackFn const&);
        ThreadFailureCallbackFn& operator=(_In_ ThreadFailureCallbackFn const&);

        TLambda m_errorFunction;
        ThreadFailureCallbackHolder m_callbackHolder;
    };

    // returns true if telemetry was reported for this error
    inline void __stdcall GetContextAndNotifyFailure(
        _Inout_ FailureInfo* pFailure,
        _Out_writes_(callContextStringLength) _Post_z_ PSTR callContextString,
        _Pre_satisfies_(callContextStringLength > 0) size_t callContextStringLength) WI_NOEXCEPT
    {
        ThreadFailureCallbackHolder::GetContextAndNotifyFailure(pFailure, callContextString, callContextStringLength);

        // Update the process-wide failure cache
        wil::SetLastError(*pFailure);
    }

    template <typename T, typename... TCtorArgs>
    void InitGlobalWithStorage(WilInitializeCommand state, void* storage, T*& global, TCtorArgs&&... args)
    {
        if ((state == WilInitializeCommand::Create) && !global)
        {
            global = ::new (storage) T(wistd::forward<TCtorArgs>(args)...);
        }
        else if ((state == WilInitializeCommand::Destroy) && global)
        {
            global->~T();
            global = nullptr;
        }
    }
} // namespace details
/// @endcond

/** Modules that cannot use CRT-based static initialization may call this method from their entrypoint
    instead. Disable the use of CRT-based initializers by defining RESULT_SUPPRESS_STATIC_INITIALIZERS
    while compiling this header.  Linking together libraries that disagree on this setting and calling
    this method will behave correctly. It may be necessary to recompile all statically linked libraries
    with the RESULT_SUPPRESS_... setting to eliminate all "LNK4201 - CRT section exists, but..." errors.
*/
inline void WilInitialize_Result(WilInitializeCommand state)
{
    static unsigned char s_processLocalData[sizeof(*details_abi::g_pProcessLocalData)];
    static unsigned char s_threadFailureCallbacks[sizeof(*details::g_pThreadFailureCallbacks)];

    details::InitGlobalWithStorage(state, s_processLocalData, details_abi::g_pProcessLocalData, "WilError_03");
    details::InitGlobalWithStorage(state, s_threadFailureCallbacks, details::g_pThreadFailureCallbacks);

    if (state == WilInitializeCommand::Create)
    {
        details::g_pfnGetContextAndNotifyFailure = details::GetContextAndNotifyFailure;
    }
}

/// @cond
namespace details
{
#ifndef RESULT_SUPPRESS_STATIC_INITIALIZERS
    __declspec(selectany) ::wil::details_abi::ProcessLocalStorage<::wil::details_abi::ProcessLocalData> g_processLocalData("WilError_03");
    __declspec(selectany) ::wil::details_abi::ThreadLocalStorage<ThreadFailureCallbackHolder*> g_threadFailureCallbacks;

    WI_HEADER_INITIALIZATION_FUNCTION(InitializeResultHeader, [] {
        g_pfnGetContextAndNotifyFailure = GetContextAndNotifyFailure;
        ::wil::details_abi::g_pProcessLocalData = &g_processLocalData;
        g_pThreadFailureCallbacks = &g_threadFailureCallbacks;
        return 1;
    });
#endif
} // namespace details
/// @endcond

// This helper functions much like scope_exit -- give it a lambda and get back a local object that can be used to
// catch all errors happening in your module through all WIL error handling mechanisms.  The lambda will be called
// once for each error throw, error return, or error catch that is handled while the returned object is still in
// scope.  Usage:
//
// auto monitor = wil::ThreadFailureCallback([](wil::FailureInfo const &failure)
// {
//     // Write your code that logs or cares about failure details here...
//     // It has access to HRESULT, filename, line number, etc through the failure param.
// });
//
// As long as the returned 'monitor' object remains in scope, the lambda will continue to receive callbacks for any
// failures that occur in this module on the calling thread.  Note that this will guarantee that the lambda will run
// for any failure that is through any of the WIL macros (THROW_XXX, RETURN_XXX, LOG_XXX, etc).

template <typename TLambda>
inline wil::details::ThreadFailureCallbackFn<TLambda> ThreadFailureCallback(_Inout_ TLambda&& fnAtExit) WI_NOEXCEPT
{
    return wil::details::ThreadFailureCallbackFn<TLambda>(nullptr, wistd::forward<TLambda>(fnAtExit));
}

// Much like ThreadFailureCallback, this class will receive WIL failure notifications from the time it's instantiated
// until the time that it's destroyed.  At any point during that time you can ask for the last failure that was seen
// by any of the WIL macros (RETURN_XXX, THROW_XXX, LOG_XXX, etc) on the current thread.
//
// This class is most useful when utilized as a member of an RAII class that's dedicated to providing logging or
// telemetry.  In the destructor of that class, if the operation had not been completed successfully (it goes out of
// scope due to early return or exception unwind before success is acknowledged) then details about the last failure
// can be retrieved and appropriately logged.
//
// Usage:
//
// class MyLogger
// {
// public:
//     MyLogger() : m_fComplete(false) {}
//     ~MyLogger()
//     {
//         if (!m_fComplete)
//         {
//             FailureInfo *pFailure = m_cache.GetFailure();
//             if (pFailure != nullptr)
//             {
//                 // Log information about pFailure (pFileure->hr, pFailure->pszFile, pFailure->uLineNumber, etc)
//             }
//             else
//             {
//                 // It's possible that you get stack unwind from an exception that did NOT come through WIL
//                 // like (std::bad_alloc from the STL).  Use a reasonable default like: HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION).
//             }
//         }
//     }
//     void Complete() { m_fComplete = true; }
// private:
//     bool m_fComplete;
//     ThreadFailureCache m_cache;
// };

class ThreadFailureCache final : public details::IFailureCallback
{
public:
    ThreadFailureCache() : m_callbackHolder(this)
    {
    }

    ThreadFailureCache(ThreadFailureCache&& rhs) WI_NOEXCEPT : m_failure(wistd::move(rhs.m_failure)), m_callbackHolder(this)
    {
    }

    ThreadFailureCache& operator=(ThreadFailureCache&& rhs) WI_NOEXCEPT
    {
        m_failure = wistd::move(rhs.m_failure);
        return *this;
    }

    void WatchCurrentThread()
    {
        m_callbackHolder.StartWatching();
    }

    void IgnoreCurrentThread()
    {
        m_callbackHolder.StopWatching();
    }

    FailureInfo const* GetFailure()
    {
        return (FAILED(m_failure.GetFailureInfo().hr) ? &(m_failure.GetFailureInfo()) : nullptr);
    }

    bool NotifyFailure(FailureInfo const& failure) WI_NOEXCEPT override
    {
        // When we "cache" a failure, we bias towards trying to find the origin of the last HRESULT
        // generated, so we ignore subsequent failures on the same error code (assuming propagation).

        if (failure.hr != m_failure.GetFailureInfo().hr)
        {
            m_failure.SetFailureInfo(failure);
        }
        return false;
    }

private:
    StoredFailureInfo m_failure;
    details::ThreadFailureCallbackHolder m_callbackHolder;
};

} // namespace wil

#pragma warning(pop)

#endif
