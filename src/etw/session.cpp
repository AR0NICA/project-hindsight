/**
 * Project Hindsight - ETW Session Implementation
 */

#include "session.h"

#include <sstream>
#include <cstring>

// Define additional constants for MinGW compatibility
#ifndef KERNEL_LOGGER_NAMEW
#define KERNEL_LOGGER_NAMEW L"NT Kernel Logger"
#endif

namespace hindsight
{
    namespace etw
    {

        // Thread-local session pointer for static callbacks
        thread_local EtwSession *EtwSession::s_currentSession = nullptr;

        EtwSession::EtwSession(const SessionConfig &config)
            : m_config(config), m_sessionHandle(0), m_traceHandle(INVALID_PROCESSTRACE_HANDLE), m_running(false), m_stopRequested(false), m_consumerThread(NULL), m_consumerThreadId(0), m_callback(nullptr)
        {
        }

        EtwSession::~EtwSession()
        {
            stop();
        }

        EtwSession::EtwSession(EtwSession &&other) noexcept
            : m_config(std::move(other.m_config)), m_sessionHandle(other.m_sessionHandle), m_traceHandle(other.m_traceHandle), m_running(other.m_running.load()), m_stopRequested(other.m_stopRequested.load()), m_consumerThread(other.m_consumerThread), m_consumerThreadId(other.m_consumerThreadId), m_callback(std::move(other.m_callback)), m_lastError(std::move(other.m_lastError)), m_stats(other.m_stats)
        {
            other.m_sessionHandle = 0;
            other.m_traceHandle = INVALID_PROCESSTRACE_HANDLE;
            other.m_running = false;
            other.m_consumerThread = NULL;
            other.m_consumerThreadId = 0;
        }

        EtwSession &EtwSession::operator=(EtwSession &&other) noexcept
        {
            if (this != &other)
            {
                stop();

                m_config = std::move(other.m_config);
                m_sessionHandle = other.m_sessionHandle;
                m_traceHandle = other.m_traceHandle;
                m_running = other.m_running.load();
                m_stopRequested = other.m_stopRequested.load();
                m_consumerThread = other.m_consumerThread;
                m_consumerThreadId = other.m_consumerThreadId;
                m_callback = std::move(other.m_callback);
                m_lastError = std::move(other.m_lastError);
                m_stats = other.m_stats;

                other.m_sessionHandle = 0;
                other.m_traceHandle = INVALID_PROCESSTRACE_HANDLE;
                other.m_running = false;
                other.m_consumerThread = NULL;
                other.m_consumerThreadId = 0;
            }
            return *this;
        }

        void EtwSession::setEventCallback(EventCallback callback)
        {
            m_callback = std::move(callback);
        }

        bool EtwSession::start()
        {
            if (m_running)
            {
                m_lastError = "Session is already running";
                return false;
            }

            if (!m_callback)
            {
                m_lastError = "Event callback not set";
                return false;
            }

            // Check admin privileges
            if (!isRunningAsAdmin())
            {
                m_lastError = "Administrator privileges required";
                return false;
            }

            // Reset state
            m_stopRequested = false;
            m_stats = Statistics();

            // Start the trace session
            if (!startTraceSession())
            {
                return false;
            }

            // Start the consumer thread
            if (!startConsumer())
            {
                stopTraceSession();
                return false;
            }

            m_running = true;
            return true;
        }

        void EtwSession::stop()
        {
            if (!m_running)
            {
                return;
            }

            m_stopRequested = true;

            // Close the trace handle to unblock ProcessTrace
            if (m_traceHandle != INVALID_PROCESSTRACE_HANDLE)
            {
                CloseTrace(m_traceHandle);
                m_traceHandle = INVALID_PROCESSTRACE_HANDLE;
            }

            // Wait for consumer thread to finish
            if (m_consumerThread != NULL)
            {
                WaitForSingleObject(m_consumerThread, INFINITE);
                CloseHandle(m_consumerThread);
                m_consumerThread = NULL;
                m_consumerThreadId = 0;
            }

            // Stop the trace session
            stopTraceSession();

            m_running = false;
        }

        bool EtwSession::isRunning() const
        {
            return m_running;
        }

        std::string EtwSession::getLastError() const
        {
            return m_lastError;
        }

        EtwSession::Statistics EtwSession::getStatistics() const
        {
            return m_stats;
        }

        bool EtwSession::startTraceSession()
        {
            // Calculate buffer size for EVENT_TRACE_PROPERTIES
            // Need space for the structure plus session name and log file name
            size_t bufferSize = sizeof(EVENT_TRACE_PROPERTIES) +
                                (m_config.sessionName.length() + 1) * sizeof(wchar_t) +
                                sizeof(wchar_t); // Empty log file name

            std::vector<uint8_t> buffer(bufferSize, 0);
            PEVENT_TRACE_PROPERTIES props = reinterpret_cast<PEVENT_TRACE_PROPERTIES>(buffer.data());

            // Initialize properties
            props->Wnode.BufferSize = static_cast<ULONG>(bufferSize);
            props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
            props->Wnode.ClientContext = 1; // Use QueryPerformanceCounter for timestamps

            // Use real-time mode with system logger for network events
            props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_SYSTEM_LOGGER_MODE;

            // Enable network TCP/IP tracing
            props->EnableFlags = EVENT_TRACE_FLAG_NETWORK_TCPIP;

            // Buffer configuration
            props->BufferSize = m_config.bufferSizeKB;
            props->MinimumBuffers = m_config.minBuffers;
            props->MaximumBuffers = m_config.maxBuffers;
            props->FlushTimer = m_config.flushTimerSec;

            // Offsets for names
            props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
            props->LogFileNameOffset = 0; // No log file

            // For system-level network tracing, we must use the NT Kernel Logger
            // Copy the kernel logger name
            wchar_t *loggerName = reinterpret_cast<wchar_t *>(
                buffer.data() + props->LoggerNameOffset);
            wcscpy(loggerName, KERNEL_LOGGER_NAMEW);

            // Try to stop any existing session first (in case of previous crash)
            ControlTraceW(0, KERNEL_LOGGER_NAMEW, props, EVENT_TRACE_CONTROL_STOP);

            // Re-initialize properties after the control call
            std::memset(buffer.data(), 0, bufferSize);
            props->Wnode.BufferSize = static_cast<ULONG>(bufferSize);
            props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
            props->Wnode.ClientContext = 1;
            props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_SYSTEM_LOGGER_MODE;
            props->EnableFlags = EVENT_TRACE_FLAG_NETWORK_TCPIP;
            props->BufferSize = m_config.bufferSizeKB;
            props->MinimumBuffers = m_config.minBuffers;
            props->MaximumBuffers = m_config.maxBuffers;
            props->FlushTimer = m_config.flushTimerSec;
            props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
            props->LogFileNameOffset = 0;

            // Start the trace session
            ULONG status = StartTraceW(&m_sessionHandle, KERNEL_LOGGER_NAMEW, props);

            if (status != ERROR_SUCCESS)
            {
                m_lastError = "Failed to start trace session: " + getEtwErrorString(status);
                return false;
            }

            return true;
        }

        bool EtwSession::startConsumer()
        {
            m_consumerThread = CreateThread(
                NULL,               // Default security attributes
                0,                  // Default stack size
                consumerThreadProc, // Thread function
                this,               // Thread parameter
                0,                  // Start immediately
                &m_consumerThreadId // Receive thread ID
            );

            if (m_consumerThread == NULL)
            {
                m_lastError = "Failed to create consumer thread";
                return false;
            }

            return true;
        }

        DWORD WINAPI EtwSession::consumerThreadProc(LPVOID param)
        {
            EtwSession *session = static_cast<EtwSession *>(param);

            // Set thread-local session pointer for static callbacks
            s_currentSession = session;

            // Set up the trace logfile structure for real-time consumption
            EVENT_TRACE_LOGFILEW logFile = {};
            logFile.LoggerName = const_cast<LPWSTR>(KERNEL_LOGGER_NAMEW);
            logFile.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
            logFile.EventRecordCallback = eventRecordCallback;
            logFile.BufferCallback = bufferCallback;

            // Open the trace
            session->m_traceHandle = OpenTraceW(&logFile);

            if (session->m_traceHandle == INVALID_PROCESSTRACE_HANDLE)
            {
                ULONG error = GetLastError();
                session->m_lastError = "Failed to open trace: " + getEtwErrorString(error);
                s_currentSession = nullptr;
                return 1;
            }

            // Process trace events (this blocks until trace is closed)
            ULONG status = ProcessTrace(&session->m_traceHandle, 1, nullptr, nullptr);

            if (status != ERROR_SUCCESS && status != ERROR_CANCELLED && !session->m_stopRequested)
            {
                session->m_lastError = "ProcessTrace failed: " + getEtwErrorString(status);
            }

            s_currentSession = nullptr;
            return 0;
        }

        void EtwSession::stopTraceSession()
        {
            if (m_sessionHandle == 0)
            {
                return;
            }

            // Allocate buffer for properties
            size_t bufferSize = sizeof(EVENT_TRACE_PROPERTIES) + 1024;
            std::vector<uint8_t> buffer(bufferSize, 0);
            PEVENT_TRACE_PROPERTIES props = reinterpret_cast<PEVENT_TRACE_PROPERTIES>(buffer.data());

            props->Wnode.BufferSize = static_cast<ULONG>(bufferSize);
            props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

            // Stop the session
            ControlTraceW(m_sessionHandle, KERNEL_LOGGER_NAMEW, props, EVENT_TRACE_CONTROL_STOP);

            m_sessionHandle = 0;
        }

        void WINAPI EtwSession::eventRecordCallback(PEVENT_RECORD eventRecord)
        {
            if (s_currentSession)
            {
                s_currentSession->processEventRecord(eventRecord);
            }
        }

        ULONG WINAPI EtwSession::bufferCallback(PEVENT_TRACE_LOGFILEW logFile)
        {
            if (s_currentSession)
            {
                s_currentSession->m_stats.buffersProcessed++;

                // Check if stop was requested
                if (s_currentSession->m_stopRequested)
                {
                    return FALSE; // Stop processing
                }
            }
            return TRUE; // Continue processing
        }

        void EtwSession::processEventRecord(PEVENT_RECORD eventRecord)
        {
            if (!eventRecord || !m_callback)
            {
                return;
            }

            m_stats.eventsProcessed++;

            // Check if this is a TCP/IP event
            if (IsEqualGUID(eventRecord->EventHeader.ProviderId, TcpIpProviderGuid))
            {
                NetworkEvent event;
                if (parseTcpEvent(eventRecord, event))
                {
                    m_stats.bytesProcessed += event.size;
                    m_callback(event);
                }
            }
            // UDP events come through the same provider for kernel logger
            else if (IsEqualGUID(eventRecord->EventHeader.ProviderId, UdpIpProviderGuid))
            {
                NetworkEvent event;
                if (parseUdpEvent(eventRecord, event))
                {
                    m_stats.bytesProcessed += event.size;
                    m_callback(event);
                }
            }
        }

        bool EtwSession::parseTcpEvent(PEVENT_RECORD eventRecord, NetworkEvent &outEvent)
        {
            uint8_t opcode = eventRecord->EventHeader.EventDescriptor.Opcode;
            const uint8_t *data = static_cast<const uint8_t *>(eventRecord->UserData);
            size_t dataSize = eventRecord->UserDataLength;

            // Determine event type
            TcpEventKind eventKind = opcodeToEventKind(opcode);
            if (eventKind == TcpEventKind::Unknown)
            {
                return false; // Unknown event type
            }

            outEvent.eventKind = eventKind;
            outEvent.protocol = Protocol::TCP;
            outEvent.timestamp = eventRecord->EventHeader.TimeStamp.QuadPart;

            bool isIPv6 = isIPv6Opcode(opcode);

            if (!isIPv6)
            {
                // IPv4 event
                if (dataSize < sizeof(TcpIpTypeGroup1IPv4))
                {
                    return false;
                }

                const TcpIpTypeGroup1IPv4 *tcpEvent =
                    reinterpret_cast<const TcpIpTypeGroup1IPv4 *>(data);

                outEvent.processId = tcpEvent->PID;
                outEvent.size = tcpEvent->size;
                outEvent.localAddress = IpAddress::fromIPv4(tcpEvent->saddr);
                outEvent.remoteAddress = IpAddress::fromIPv4(tcpEvent->daddr);
                outEvent.localPort = ntohs(tcpEvent->sport);
                outEvent.remotePort = ntohs(tcpEvent->dport);
                outEvent.sequenceNumber = tcpEvent->seqnum;
            }
            else
            {
                // IPv6 event
                if (dataSize < sizeof(TcpIpTypeGroup3IPv6))
                {
                    return false;
                }

                const TcpIpTypeGroup3IPv6 *tcpEvent =
                    reinterpret_cast<const TcpIpTypeGroup3IPv6 *>(data);

                outEvent.processId = tcpEvent->PID;
                outEvent.size = tcpEvent->size;
                outEvent.localAddress = IpAddress::fromIPv6(tcpEvent->saddr);
                outEvent.remoteAddress = IpAddress::fromIPv6(tcpEvent->daddr);
                outEvent.localPort = ntohs(tcpEvent->sport);
                outEvent.remotePort = ntohs(tcpEvent->dport);
                outEvent.sequenceNumber = tcpEvent->seqnum;
            }

            return true;
        }

        bool EtwSession::parseUdpEvent(PEVENT_RECORD eventRecord, NetworkEvent &outEvent)
        {
            uint8_t opcode = eventRecord->EventHeader.EventDescriptor.Opcode;
            const uint8_t *data = static_cast<const uint8_t *>(eventRecord->UserData);
            size_t dataSize = eventRecord->UserDataLength;

            // Map UDP opcodes to event kinds
            TcpEventKind eventKind;
            switch (opcode)
            {
            case UdpEventType::SendIPv4:
            case UdpEventType::SendIPv6:
                eventKind = TcpEventKind::Send;
                break;
            case UdpEventType::RecvIPv4:
            case UdpEventType::RecvIPv6:
                eventKind = TcpEventKind::Receive;
                break;
            default:
                return false; // Unknown UDP event
            }

            outEvent.eventKind = eventKind;
            outEvent.protocol = Protocol::UDP;
            outEvent.timestamp = eventRecord->EventHeader.TimeStamp.QuadPart;

            bool isIPv6 = isIPv6Opcode(opcode);

            if (!isIPv6)
            {
                // IPv4 event
                if (dataSize < sizeof(UdpIpTypeGroup1IPv4))
                {
                    return false;
                }

                const UdpIpTypeGroup1IPv4 *udpEvent =
                    reinterpret_cast<const UdpIpTypeGroup1IPv4 *>(data);

                outEvent.processId = udpEvent->PID;
                outEvent.size = udpEvent->size;
                outEvent.localAddress = IpAddress::fromIPv4(udpEvent->saddr);
                outEvent.remoteAddress = IpAddress::fromIPv4(udpEvent->daddr);
                outEvent.localPort = ntohs(udpEvent->sport);
                outEvent.remotePort = ntohs(udpEvent->dport);
                outEvent.sequenceNumber = udpEvent->seqnum;
            }
            else
            {
                // IPv6 event
                if (dataSize < sizeof(UdpIpTypeGroup2IPv6))
                {
                    return false;
                }

                const UdpIpTypeGroup2IPv6 *udpEvent =
                    reinterpret_cast<const UdpIpTypeGroup2IPv6 *>(data);

                outEvent.processId = udpEvent->PID;
                outEvent.size = udpEvent->size;
                outEvent.localAddress = IpAddress::fromIPv6(udpEvent->saddr);
                outEvent.remoteAddress = IpAddress::fromIPv6(udpEvent->daddr);
                outEvent.localPort = ntohs(udpEvent->sport);
                outEvent.remotePort = ntohs(udpEvent->dport);
                outEvent.sequenceNumber = udpEvent->seqnum;
            }

            return true;
        }

        bool isRunningAsAdmin()
        {
            BOOL isAdmin = FALSE;
            PSID adminGroup = nullptr;

            SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;

            if (AllocateAndInitializeSid(&ntAuthority, 2,
                                         SECURITY_BUILTIN_DOMAIN_RID,
                                         DOMAIN_ALIAS_RID_ADMINS,
                                         0, 0, 0, 0, 0, 0,
                                         &adminGroup))
            {
                CheckTokenMembership(nullptr, adminGroup, &isAdmin);
                FreeSid(adminGroup);
            }

            return isAdmin != FALSE;
        }

        std::string getEtwErrorString(ULONG errorCode)
        {
            std::ostringstream oss;

            switch (errorCode)
            {
            case ERROR_SUCCESS:
                return "Success";
            case ERROR_ACCESS_DENIED:
                return "Access denied - administrator privileges required";
            case ERROR_ALREADY_EXISTS:
                return "Session already exists";
            case ERROR_BAD_LENGTH:
                return "Bad buffer length";
            case ERROR_INVALID_PARAMETER:
                return "Invalid parameter";
            case ERROR_NO_SYSTEM_RESOURCES:
                return "Insufficient system resources";
            case ERROR_WMI_INSTANCE_NOT_FOUND:
                return "Session not found";
            case ERROR_CANCELLED:
                return "Operation cancelled";
            default:
                oss << "Error code " << errorCode;
                return oss.str();
            }
        }

    } // namespace etw
} // namespace hindsight
