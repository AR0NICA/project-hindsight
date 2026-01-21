/**
 * Project Hindsight - ETW Session Manager
 *
 * Manages Event Tracing for Windows (ETW) sessions for network monitoring.
 * Handles session lifecycle, event consumption, and callback dispatch.
 */

#ifndef HINDSIGHT_ETW_SESSION_H
#define HINDSIGHT_ETW_SESSION_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>

// Use our compatibility header for MinGW
#include "etw_compat.h"

#include <string>
#include <functional>
#include <atomic>
#include <memory>
#include <vector>

#include "events.h"

namespace hindsight
{
    namespace etw
    {

        /**
         * Session configuration options.
         */
        struct SessionConfig
        {
            // Session name (must be unique on the system)
            std::wstring sessionName = L"HindsightNetworkMonitor";

            // Buffer configuration
            uint32_t bufferSizeKB = 64; // Size of each buffer in KB
            uint32_t minBuffers = 4;    // Minimum number of buffers
            uint32_t maxBuffers = 64;   // Maximum number of buffers
            uint32_t flushTimerSec = 1; // Flush interval in seconds

            // What to trace
            bool traceTcp = true; // Trace TCP events
            bool traceUdp = true; // Trace UDP events (via kernel logger)

            // Default configuration
            static SessionConfig defaultConfig()
            {
                return SessionConfig();
            }
        };

        /**
         * Callback function type for network events.
         *
         * @param event The parsed network event
         */
        using EventCallback = std::function<void(const NetworkEvent &event)>;

        /**
         * ETW Session Manager.
         *
         * Manages the lifecycle of an ETW trace session for network monitoring.
         * Supports starting, stopping, and processing network events in real-time.
         *
         * Thread Safety:
         * - start() and stop() should be called from the same thread
         * - Event callbacks may be called from a different thread
         * - Use appropriate synchronization in callback handlers
         *
         * Usage:
         *   EtwSession session;
         *   session.setEventCallback([](const NetworkEvent& e) {
         *       // Handle event
         *   });
         *   if (session.start()) {
         *       // Session running, events will be delivered via callback
         *       // ...
         *       session.stop();
         *   }
         */
        class EtwSession
        {
        public:
            /**
             * Constructs an ETW session with the given configuration.
             *
             * @param config Session configuration options
             */
            explicit EtwSession(const SessionConfig &config = SessionConfig::defaultConfig());

            /**
             * Destructor. Stops the session if running.
             */
            ~EtwSession();

            // Non-copyable
            EtwSession(const EtwSession &) = delete;
            EtwSession &operator=(const EtwSession &) = delete;

            // Movable
            EtwSession(EtwSession &&other) noexcept;
            EtwSession &operator=(EtwSession &&other) noexcept;

            /**
             * Sets the callback function for network events.
             * Must be set before calling start().
             *
             * @param callback Function to call for each network event
             */
            void setEventCallback(EventCallback callback);

            /**
             * Starts the ETW trace session.
             * Requires administrator privileges.
             *
             * @return true if session started successfully, false otherwise
             */
            bool start();

            /**
             * Stops the ETW trace session.
             * Safe to call multiple times or if session is not running.
             */
            void stop();

            /**
             * Checks if the session is currently running.
             *
             * @return true if session is active
             */
            bool isRunning() const;

            /**
             * Gets the last error message.
             *
             * @return Error description string
             */
            std::string getLastError() const;

            /**
             * Gets statistics about the session.
             */
            struct Statistics
            {
                uint64_t eventsProcessed = 0;
                uint64_t bytesProcessed = 0;
                uint64_t buffersProcessed = 0;
                uint64_t buffersLost = 0;
                uint64_t eventsLost = 0;
            };

            Statistics getStatistics() const;

        private:
            // Session configuration
            SessionConfig m_config;

            // ETW handles
            TRACEHANDLE m_sessionHandle;
            TRACEHANDLE m_traceHandle;

            // Session state
            std::atomic<bool> m_running;
            std::atomic<bool> m_stopRequested;

            // Consumer thread (Windows native thread)
            HANDLE m_consumerThread;
            DWORD m_consumerThreadId;

            // Event callback
            EventCallback m_callback;

            // Error state
            mutable std::string m_lastError;

            // Statistics
            mutable Statistics m_stats;

            // Internal methods
            bool startTraceSession();
            bool startConsumer();
            void stopTraceSession();

            // ETW callbacks (static, called by Windows)
            static void WINAPI eventRecordCallback(PEVENT_RECORD eventRecord);
            static ULONG WINAPI bufferCallback(PEVENT_TRACE_LOGFILEW logFile);
            static DWORD WINAPI consumerThreadProc(LPVOID param);

            // Event parsing
            void processEventRecord(PEVENT_RECORD eventRecord);
            bool parseTcpEvent(PEVENT_RECORD eventRecord, NetworkEvent &outEvent);
            bool parseUdpEvent(PEVENT_RECORD eventRecord, NetworkEvent &outEvent);

            // Thread-local session pointer for callbacks
            static thread_local EtwSession *s_currentSession;
        };

        /**
         * Checks if the current process has administrator privileges.
         *
         * @return true if running as administrator
         */
        bool isRunningAsAdmin();

        /**
         * Gets a human-readable description of an ETW error code.
         *
         * @param errorCode The Windows error code
         * @return Error description string
         */
        std::string getEtwErrorString(ULONG errorCode);

    } // namespace etw
} // namespace hindsight

#endif // HINDSIGHT_ETW_SESSION_H
