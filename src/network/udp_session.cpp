/**
 * Project Hindsight - UDP Virtual Session Implementation
 */

#include "udp_session.h"

#include <cstring>
#include <sstream>
#include <algorithm>

namespace hindsight
{
    namespace network
    {

        // RAII wrapper for CRITICAL_SECTION
        class CriticalSectionLock
        {
        public:
            explicit CriticalSectionLock(CRITICAL_SECTION &cs) : m_cs(cs)
            {
                EnterCriticalSection(&m_cs);
            }
            ~CriticalSectionLock()
            {
                LeaveCriticalSection(&m_cs);
            }
            CriticalSectionLock(const CriticalSectionLock &) = delete;
            CriticalSectionLock &operator=(const CriticalSectionLock &) = delete;

        private:
            CRITICAL_SECTION &m_cs;
        };

        // ============================================================================
        // UdpSessionKey Implementation
        // ============================================================================

        bool UdpSessionKey::operator==(const UdpSessionKey &other) const
        {
            if (ipVersion != other.ipVersion)
                return false;
            if (localPort != other.localPort)
                return false;
            if (remotePort != other.remotePort)
                return false;

            size_t addrLen = (ipVersion == 4) ? 4 : 16;
            if (std::memcmp(localAddr, other.localAddr, addrLen) != 0)
                return false;
            if (std::memcmp(remoteAddr, other.remoteAddr, addrLen) != 0)
                return false;

            return true;
        }

        std::string UdpSessionKey::toString() const
        {
            std::ostringstream oss;

            // Format local address
            if (ipVersion == 4)
            {
                oss << static_cast<int>(localAddr[0]) << "."
                    << static_cast<int>(localAddr[1]) << "."
                    << static_cast<int>(localAddr[2]) << "."
                    << static_cast<int>(localAddr[3]);
            }
            else
            {
                // IPv6 simplified format
                for (int i = 0; i < 16; i += 2)
                {
                    if (i > 0)
                        oss << ":";
                    uint16_t word = (static_cast<uint16_t>(localAddr[i]) << 8) | localAddr[i + 1];
                    oss << std::hex << word;
                }
                oss << std::dec;
            }

            oss << ":" << localPort << " <-> ";

            // Format remote address
            if (ipVersion == 4)
            {
                oss << static_cast<int>(remoteAddr[0]) << "."
                    << static_cast<int>(remoteAddr[1]) << "."
                    << static_cast<int>(remoteAddr[2]) << "."
                    << static_cast<int>(remoteAddr[3]);
            }
            else
            {
                for (int i = 0; i < 16; i += 2)
                {
                    if (i > 0)
                        oss << ":";
                    uint16_t word = (static_cast<uint16_t>(remoteAddr[i]) << 8) | remoteAddr[i + 1];
                    oss << std::hex << word;
                }
                oss << std::dec;
            }

            oss << ":" << remotePort;

            return oss.str();
        }

        // ============================================================================
        // UdpSessionKeyHash Implementation
        // ============================================================================

        size_t UdpSessionKeyHash::operator()(const UdpSessionKey &key) const
        {
            // FNV-1a hash
            const size_t FNV_OFFSET = 14695981039346656037ULL;
            const size_t FNV_PRIME = 1099511628211ULL;

            size_t hash = FNV_OFFSET;

            // Hash IP version
            hash ^= key.ipVersion;
            hash *= FNV_PRIME;

            // Hash local address
            size_t addrLen = (key.ipVersion == 4) ? 4 : 16;
            for (size_t i = 0; i < addrLen; ++i)
            {
                hash ^= key.localAddr[i];
                hash *= FNV_PRIME;
            }

            // Hash local port
            hash ^= (key.localPort & 0xFF);
            hash *= FNV_PRIME;
            hash ^= ((key.localPort >> 8) & 0xFF);
            hash *= FNV_PRIME;

            // Hash remote address
            for (size_t i = 0; i < addrLen; ++i)
            {
                hash ^= key.remoteAddr[i];
                hash *= FNV_PRIME;
            }

            // Hash remote port
            hash ^= (key.remotePort & 0xFF);
            hash *= FNV_PRIME;
            hash ^= ((key.remotePort >> 8) & 0xFF);
            hash *= FNV_PRIME;

            return hash;
        }

        // ============================================================================
        // UdpSession Implementation
        // ============================================================================

        double UdpSession::durationSeconds() const
        {
            auto now = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime);
            return duration.count() / 1000.0;
        }

        double UdpSession::idleSeconds() const
        {
            auto now = std::chrono::steady_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastActivityTime);
            return duration.count() / 1000.0;
        }

        // ============================================================================
        // UdpSessionManager Implementation
        // ============================================================================

        UdpSessionManager::UdpSessionManager(const UdpSessionConfig &config)
            : m_config(config), m_callback(nullptr)
        {
            InitializeCriticalSection(&m_cs);

            // Reserve space for expected sessions to reduce rehashing
            if (m_config.maxSessions > 0)
            {
                m_sessions.reserve(std::min(m_config.maxSessions, size_t(1000)));
            }
            else
            {
                m_sessions.reserve(1000);
            }
        }

        UdpSessionManager::~UdpSessionManager()
        {
            DeleteCriticalSection(&m_cs);
        }

        void UdpSessionManager::setSessionCallback(UdpSessionCallback callback)
        {
            CriticalSectionLock lock(m_cs);
            m_callback = std::move(callback);
        }

        void UdpSessionManager::recordPacket(
            uint8_t ipVersion,
            const uint8_t *srcAddr,
            uint16_t srcPort,
            const uint8_t *dstAddr,
            uint16_t dstPort,
            uint32_t size,
            bool isSend,
            uint32_t processId)
        {
            // Create normalized key (direction-independent)
            UdpSessionKey key = makeNormalizedKey(ipVersion, srcAddr, srcPort, dstAddr, dstPort);

            // isSend is directly from the caller's perspective:
            // true = outgoing packet (this machine sending)
            // false = incoming packet (this machine receiving)
            // This is independent of key normalization.
            bool isOutgoing = isSend;

            CriticalSectionLock lock(m_cs);

            // Check if session exists
            auto it = m_sessions.find(key);

            if (it == m_sessions.end())
            {
                // Check max sessions limit
                if (m_config.maxSessions > 0 && m_sessions.size() >= m_config.maxSessions)
                {
                    // At limit, don't create new session
                    return;
                }

                // Create new session
                UdpSession session;
                session.key = key;
                session.processId = processId;
                session.startTime = std::chrono::steady_clock::now();
                session.lastActivityTime = session.startTime;

                if (isOutgoing)
                {
                    session.stats.packetsSent = 1;
                    session.stats.bytesSent = size;
                }
                else
                {
                    session.stats.packetsReceived = 1;
                    session.stats.bytesReceived = size;
                }

                auto result = m_sessions.emplace(key, session);

                // Update aggregate stats
                if (isOutgoing)
                {
                    m_aggregateStats.packetsSent++;
                    m_aggregateStats.bytesSent += size;
                }
                else
                {
                    m_aggregateStats.packetsReceived++;
                    m_aggregateStats.bytesReceived += size;
                }

                // Notify callback
                if (m_callback)
                {
                    m_callback(UdpSessionEvent::Created, result.first->second);
                }
            }
            else
            {
                // Update existing session
                UdpSession &session = it->second;
                session.lastActivityTime = std::chrono::steady_clock::now();

                if (processId != 0 && session.processId == 0)
                {
                    session.processId = processId;
                }

                if (isOutgoing)
                {
                    session.stats.packetsSent++;
                    session.stats.bytesSent += size;
                    m_aggregateStats.packetsSent++;
                    m_aggregateStats.bytesSent += size;
                }
                else
                {
                    session.stats.packetsReceived++;
                    session.stats.bytesReceived += size;
                    m_aggregateStats.packetsReceived++;
                    m_aggregateStats.bytesReceived += size;
                }

                // Notify callback
                if (m_callback)
                {
                    m_callback(UdpSessionEvent::Updated, session);
                }
            }
        }

        size_t UdpSessionManager::cleanupExpiredSessions()
        {
            std::vector<UdpSession> expiredSessions;

            {
                CriticalSectionLock lock(m_cs);

                auto now = std::chrono::steady_clock::now();
                auto timeout = std::chrono::seconds(m_config.timeoutSeconds);

                for (auto it = m_sessions.begin(); it != m_sessions.end();)
                {
                    auto elapsed = now - it->second.lastActivityTime;

                    if (elapsed > timeout)
                    {
                        expiredSessions.push_back(it->second);
                        it = m_sessions.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }
            }

            // Notify callbacks outside the lock
            if (m_callback)
            {
                for (const auto &session : expiredSessions)
                {
                    m_callback(UdpSessionEvent::Expired, session);
                }
            }

            return expiredSessions.size();
        }

        size_t UdpSessionManager::getSessionCount() const
        {
            CriticalSectionLock lock(m_cs);
            return m_sessions.size();
        }

        std::vector<UdpSession> UdpSessionManager::getActiveSessions() const
        {
            CriticalSectionLock lock(m_cs);

            std::vector<UdpSession> result;
            result.reserve(m_sessions.size());

            for (const auto &pair : m_sessions)
            {
                result.push_back(pair.second);
            }

            return result;
        }

        bool UdpSessionManager::findSession(const UdpSessionKey &key, UdpSession &outSession) const
        {
            CriticalSectionLock lock(m_cs);

            auto it = m_sessions.find(key);
            if (it != m_sessions.end())
            {
                outSession = it->second;
                return true;
            }

            return false;
        }

        void UdpSessionManager::clear()
        {
            CriticalSectionLock lock(m_cs);
            m_sessions.clear();
            m_aggregateStats = UdpSessionStats();
        }

        UdpSessionStats UdpSessionManager::getAggregateStats() const
        {
            CriticalSectionLock lock(m_cs);
            return m_aggregateStats;
        }

        UdpSessionKey UdpSessionManager::makeNormalizedKey(
            uint8_t ipVersion,
            const uint8_t *srcAddr,
            uint16_t srcPort,
            const uint8_t *dstAddr,
            uint16_t dstPort) const
        {
            UdpSessionKey key;
            std::memset(&key, 0, sizeof(key));
            key.ipVersion = ipVersion;

            size_t addrLen = (ipVersion == 4) ? 4 : 16;

            // Normalize by putting "smaller" endpoint as local
            if (compareAddresses(ipVersion, srcAddr, srcPort, dstAddr, dstPort) <= 0)
            {
                std::memcpy(key.localAddr, srcAddr, addrLen);
                key.localPort = srcPort;
                std::memcpy(key.remoteAddr, dstAddr, addrLen);
                key.remotePort = dstPort;
            }
            else
            {
                std::memcpy(key.localAddr, dstAddr, addrLen);
                key.localPort = dstPort;
                std::memcpy(key.remoteAddr, srcAddr, addrLen);
                key.remotePort = srcPort;
            }

            return key;
        }

        int UdpSessionManager::compareAddresses(
            uint8_t ipVersion,
            const uint8_t *addr1,
            uint16_t port1,
            const uint8_t *addr2,
            uint16_t port2) const
        {
            size_t addrLen = (ipVersion == 4) ? 4 : 16;

            // Compare addresses first
            int cmp = std::memcmp(addr1, addr2, addrLen);
            if (cmp != 0)
                return cmp;

            // Addresses equal, compare ports
            if (port1 < port2)
                return -1;
            if (port1 > port2)
                return 1;

            return 0;
        }

    } // namespace network
} // namespace hindsight
