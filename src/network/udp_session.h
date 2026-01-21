/**
 * Project Hindsight - UDP Virtual Session Manager
 *
 * UDP is connectionless, so we create "virtual sessions" by grouping
 * packets with the same 5-tuple (protocol, src IP, src port, dst IP, dst port).
 * Sessions expire after a configurable timeout of inactivity.
 */

#ifndef HINDSIGHT_UDP_SESSION_H
#define HINDSIGHT_UDP_SESSION_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <Windows.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <chrono>
#include <functional>
#include <vector>

namespace hindsight
{
    namespace network
    {

        /**
         * 5-tuple key for identifying a UDP session.
         * Note: We normalize direction by always storing the "smaller" endpoint first.
         */
        struct UdpSessionKey
        {
            uint8_t ipVersion; // 4 or 6

            // For IPv4: only first 4 bytes used
            // For IPv6: all 16 bytes used
            uint8_t localAddr[16];
            uint16_t localPort;

            uint8_t remoteAddr[16];
            uint16_t remotePort;

            bool operator==(const UdpSessionKey &other) const;

            // Generate a string representation for debugging
            std::string toString() const;
        };

        /**
         * Hash function for UdpSessionKey.
         */
        struct UdpSessionKeyHash
        {
            size_t operator()(const UdpSessionKey &key) const;
        };

        /**
         * Statistics for a single UDP virtual session.
         */
        struct UdpSessionStats
        {
            uint64_t packetsSent = 0;
            uint64_t packetsReceived = 0;
            uint64_t bytesSent = 0;
            uint64_t bytesReceived = 0;

            uint64_t totalPackets() const { return packetsSent + packetsReceived; }
            uint64_t totalBytes() const { return bytesSent + bytesReceived; }
        };

        /**
         * Represents a single UDP virtual session.
         */
        struct UdpSession
        {
            UdpSessionKey key;

            // Process ID (may be 0 if unknown)
            uint32_t processId = 0;

            // Timing
            std::chrono::steady_clock::time_point startTime;
            std::chrono::steady_clock::time_point lastActivityTime;

            // Statistics
            UdpSessionStats stats;

            // Duration in seconds since session start
            double durationSeconds() const;

            // Seconds since last activity
            double idleSeconds() const;
        };

        /**
         * Callback for session events.
         */
        enum class UdpSessionEvent
        {
            Created, // New session started
            Updated, // Existing session got new data
            Expired  // Session timed out and was removed
        };

        using UdpSessionCallback = std::function<void(
            UdpSessionEvent event,
            const UdpSession &session)>;

        /**
         * Configuration for the UDP session manager.
         */
        struct UdpSessionConfig
        {
            // Session timeout in seconds (default 30 seconds)
            uint32_t timeoutSeconds = 30;

            // Cleanup interval in seconds (how often to check for expired sessions)
            uint32_t cleanupIntervalSeconds = 5;

            // Maximum number of sessions to track (0 = unlimited)
            size_t maxSessions = 10000;

            static UdpSessionConfig defaultConfig()
            {
                return UdpSessionConfig();
            }
        };

        /**
         * UDP Virtual Session Manager.
         *
         * Groups UDP packets into logical sessions based on 5-tuple.
         * Thread-safe for concurrent access.
         *
         * Usage:
         *   UdpSessionManager manager;
         *   manager.setSessionCallback([](UdpSessionEvent e, const UdpSession& s) {
         *       // Handle session events
         *   });
         *
         *   // For each UDP packet:
         *   manager.recordPacket(...);
         *
         *   // Periodically call cleanup:
         *   manager.cleanupExpiredSessions();
         */
        class UdpSessionManager
        {
        public:
            /**
             * Constructs manager with the given configuration.
             */
            explicit UdpSessionManager(const UdpSessionConfig &config = UdpSessionConfig::defaultConfig());

            ~UdpSessionManager();

            // Non-copyable
            UdpSessionManager(const UdpSessionManager &) = delete;
            UdpSessionManager &operator=(const UdpSessionManager &) = delete;

            /**
             * Sets the callback for session events.
             */
            void setSessionCallback(UdpSessionCallback callback);

            /**
             * Records a UDP packet, creating or updating a session.
             *
             * @param ipVersion 4 for IPv4, 6 for IPv6
             * @param srcAddr Source IP address (4 or 16 bytes)
             * @param srcPort Source port
             * @param dstAddr Destination IP address (4 or 16 bytes)
             * @param dstPort Destination port
             * @param size Packet size in bytes
             * @param isSend true if outgoing, false if incoming
             * @param processId Process ID (0 if unknown)
             */
            void recordPacket(
                uint8_t ipVersion,
                const uint8_t *srcAddr,
                uint16_t srcPort,
                const uint8_t *dstAddr,
                uint16_t dstPort,
                uint32_t size,
                bool isSend,
                uint32_t processId = 0);

            /**
             * Removes sessions that have been inactive longer than the timeout.
             * Should be called periodically.
             *
             * @return Number of sessions removed
             */
            size_t cleanupExpiredSessions();

            /**
             * Gets the current number of active sessions.
             */
            size_t getSessionCount() const;

            /**
             * Gets a snapshot of all active sessions.
             * Note: This copies all sessions, use sparingly.
             */
            std::vector<UdpSession> getActiveSessions() const;

            /**
             * Finds a session by key.
             *
             * @param key Session key to search for
             * @param outSession Output parameter for the found session
             * @return true if found, false otherwise
             */
            bool findSession(const UdpSessionKey &key, UdpSession &outSession) const;

            /**
             * Clears all sessions.
             */
            void clear();

            /**
             * Gets aggregate statistics across all sessions.
             */
            UdpSessionStats getAggregateStats() const;

        private:
            UdpSessionConfig m_config;
            UdpSessionCallback m_callback;

            // Windows Critical Section for thread safety (MinGW lacks std::mutex)
            mutable CRITICAL_SECTION m_cs;
            std::unordered_map<UdpSessionKey, UdpSession, UdpSessionKeyHash> m_sessions;

            // Aggregate stats
            UdpSessionStats m_aggregateStats;

            // Create a normalized key (ensures consistent direction)
            UdpSessionKey makeNormalizedKey(
                uint8_t ipVersion,
                const uint8_t *srcAddr,
                uint16_t srcPort,
                const uint8_t *dstAddr,
                uint16_t dstPort) const;

            // Compare addresses (returns -1, 0, or 1)
            int compareAddresses(
                uint8_t ipVersion,
                const uint8_t *addr1,
                uint16_t port1,
                const uint8_t *addr2,
                uint16_t port2) const;
        };

    } // namespace network
} // namespace hindsight

#endif // HINDSIGHT_UDP_SESSION_H
