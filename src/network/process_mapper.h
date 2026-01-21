/**
 * Project Hindsight - Process Mapper
 *
 * Maps network connections to processes using IP Helper API.
 * Provides process name resolution and caching.
 */

#ifndef HINDSIGHT_PROCESS_MAPPER_H
#define HINDSIGHT_PROCESS_MAPPER_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#include <iphlpapi.h>
#include <psapi.h>

#include <string>
#include <unordered_map>
#include <chrono>
#include <cstdint>

namespace hindsight
{
    namespace network
    {

        /**
         * Process information structure.
         */
        struct ProcessInfo
        {
            uint32_t pid = 0;
            std::string name; // Process name (e.g., "chrome.exe")
            std::string path; // Full path (if available)

            bool isValid() const { return pid != 0 && !name.empty(); }
        };

        /**
         * TCP connection state enumeration.
         */
        enum class TcpState
        {
            Unknown = 0,
            Closed,
            Listen,
            SynSent,
            SynReceived,
            Established,
            FinWait1,
            FinWait2,
            CloseWait,
            Closing,
            LastAck,
            TimeWait,
            DeleteTcb
        };

        /**
         * Converts TCP state to human-readable string.
         */
        const char *tcpStateToString(TcpState state);

        /**
         * Connection tuple for identifying a connection.
         */
        struct ConnectionKey
        {
            uint8_t protocol;  // IPPROTO_TCP or IPPROTO_UDP
            uint8_t ipVersion; // 4 or 6

            uint8_t localAddr[16];
            uint16_t localPort;

            uint8_t remoteAddr[16];
            uint16_t remotePort;

            bool operator==(const ConnectionKey &other) const;
        };

        /**
         * Hash function for ConnectionKey.
         */
        struct ConnectionKeyHash
        {
            size_t operator()(const ConnectionKey &key) const;
        };

        /**
         * Configuration for the process mapper.
         */
        struct ProcessMapperConfig
        {
            // Process name cache duration in seconds
            uint32_t processCacheSeconds = 30;

            // Connection table cache duration in milliseconds
            uint32_t connectionCacheMs = 500;

            // Maximum cached process names
            size_t maxCachedProcesses = 1000;

            static ProcessMapperConfig defaultConfig()
            {
                return ProcessMapperConfig();
            }
        };

        /**
         * Process Mapper.
         *
         * Maps network connections to their owning processes.
         * Uses Windows IP Helper API (GetExtendedTcpTable, GetExtendedUdpTable).
         *
         * Thread Safety:
         * - All methods are thread-safe via internal critical section.
         *
         * Usage:
         *   ProcessMapper mapper;
         *   uint32_t pid = mapper.getProcessForConnection(...);
         *   ProcessInfo info = mapper.getProcessInfo(pid);
         */
        class ProcessMapper
        {
        public:
            /**
             * Constructs the mapper with given configuration.
             */
            explicit ProcessMapper(const ProcessMapperConfig &config = ProcessMapperConfig::defaultConfig());

            ~ProcessMapper();

            // Non-copyable
            ProcessMapper(const ProcessMapper &) = delete;
            ProcessMapper &operator=(const ProcessMapper &) = delete;

            /**
             * Gets the process ID owning a connection.
             *
             * @param protocol IPPROTO_TCP or IPPROTO_UDP
             * @param ipVersion 4 for IPv4, 6 for IPv6
             * @param localAddr Local IP address (4 or 16 bytes)
             * @param localPort Local port
             * @param remoteAddr Remote IP address (4 or 16 bytes, ignored for UDP)
             * @param remotePort Remote port (ignored for UDP)
             * @return Process ID, or 0 if not found
             */
            uint32_t getProcessForConnection(
                uint8_t protocol,
                uint8_t ipVersion,
                const uint8_t *localAddr,
                uint16_t localPort,
                const uint8_t *remoteAddr = nullptr,
                uint16_t remotePort = 0);

            /**
             * Gets the process ID for a TCP connection.
             */
            uint32_t getTcpProcess(
                uint8_t ipVersion,
                const uint8_t *localAddr,
                uint16_t localPort,
                const uint8_t *remoteAddr,
                uint16_t remotePort);

            /**
             * Gets the process ID for a UDP "connection" (by local endpoint).
             */
            uint32_t getUdpProcess(
                uint8_t ipVersion,
                const uint8_t *localAddr,
                uint16_t localPort);

            /**
             * Gets process information by PID.
             * Uses caching to reduce system calls.
             *
             * @param pid Process ID
             * @return ProcessInfo (may have empty name if process not found)
             */
            ProcessInfo getProcessInfo(uint32_t pid);

            /**
             * Gets the process name by PID (cached).
             *
             * @param pid Process ID
             * @return Process name, or empty string if not found
             */
            std::string getProcessName(uint32_t pid);

            /**
             * Forces refresh of connection tables.
             * Normally tables are refreshed based on cache timeout.
             */
            void refreshConnectionTables();

            /**
             * Clears all caches.
             */
            void clearCaches();

            /**
             * Gets statistics about cache hits/misses.
             */
            struct Statistics
            {
                uint64_t cacheHits = 0;
                uint64_t cacheMisses = 0;
                uint64_t tableRefreshes = 0;
            };

            Statistics getStatistics() const;

        private:
            ProcessMapperConfig m_config;

            // Critical section for thread safety
            mutable CRITICAL_SECTION m_cs;

            // Process name cache
            struct CachedProcess
            {
                ProcessInfo info;
                std::chrono::steady_clock::time_point cacheTime;
            };
            std::unordered_map<uint32_t, CachedProcess> m_processCache;

            // Connection to PID cache
            std::unordered_map<ConnectionKey, uint32_t, ConnectionKeyHash> m_connectionCache;
            std::chrono::steady_clock::time_point m_lastConnectionRefresh;

            // Statistics
            mutable Statistics m_stats;

            // Internal methods
            void refreshTcpTable4();
            void refreshTcpTable6();
            void refreshUdpTable4();
            void refreshUdpTable6();

            bool isConnectionCacheValid() const;
            bool isProcessCacheValid(const CachedProcess &cached) const;

            ProcessInfo queryProcessInfo(uint32_t pid);
        };

    } // namespace network
} // namespace hindsight

#endif // HINDSIGHT_PROCESS_MAPPER_H
