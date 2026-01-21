/**
 * Project Hindsight - Process Mapper Implementation
 */

#include "process_mapper.h"

#include <cstring>
#include <algorithm>
#include <vector>

// MinGW compatibility - define missing constants and types
#ifndef TCP_TABLE_OWNER_PID_ALL
#define TCP_TABLE_OWNER_PID_ALL 5
#endif

#ifndef UDP_TABLE_OWNER_PID
#define UDP_TABLE_OWNER_PID 1
#endif

#ifndef NO_ERROR
#define NO_ERROR 0
#endif

// UDP table structures for MinGW (if not defined)
#ifndef MIB_UDPROW_OWNER_PID
typedef struct _MIB_UDPROW_OWNER_PID
{
    DWORD dwLocalAddr;
    DWORD dwLocalPort;
    DWORD dwOwningPid;
} MIB_UDPROW_OWNER_PID, *PMIB_UDPROW_OWNER_PID;

typedef struct _MIB_UDPTABLE_OWNER_PID
{
    DWORD dwNumEntries;
    MIB_UDPROW_OWNER_PID table[1];
} MIB_UDPTABLE_OWNER_PID, *PMIB_UDPTABLE_OWNER_PID;
#endif

#ifndef MIB_UDP6ROW_OWNER_PID
typedef struct _MIB_UDP6ROW_OWNER_PID
{
    UCHAR ucLocalAddr[16];
    DWORD dwLocalScopeId;
    DWORD dwLocalPort;
    DWORD dwOwningPid;
} MIB_UDP6ROW_OWNER_PID, *PMIB_UDP6ROW_OWNER_PID;

typedef struct _MIB_UDP6TABLE_OWNER_PID
{
    DWORD dwNumEntries;
    MIB_UDP6ROW_OWNER_PID table[1];
} MIB_UDP6TABLE_OWNER_PID, *PMIB_UDP6TABLE_OWNER_PID;
#endif

// Function pointer types for dynamically loaded IP Helper functions
typedef DWORD(WINAPI *GetExtendedTcpTableFunc)(
    PVOID pTcpTable, PDWORD pdwSize, BOOL bOrder,
    ULONG ulAf, ULONG TableClass, ULONG Reserved);

typedef DWORD(WINAPI *GetExtendedUdpTableFunc)(
    PVOID pUdpTable, PDWORD pdwSize, BOOL bOrder,
    ULONG ulAf, ULONG TableClass, ULONG Reserved);

// Global function pointers (loaded once)
static GetExtendedTcpTableFunc g_GetExtendedTcpTable = nullptr;
static GetExtendedUdpTableFunc g_GetExtendedUdpTable = nullptr;
static bool g_iphlpapiLoaded = false;

static void loadIphlpapiFunctions()
{
    if (g_iphlpapiLoaded)
        return;

    HMODULE hIphlpapi = GetModuleHandleA("iphlpapi.dll");
    if (!hIphlpapi)
    {
        hIphlpapi = LoadLibraryA("iphlpapi.dll");
    }

    if (hIphlpapi)
    {
        g_GetExtendedTcpTable = (GetExtendedTcpTableFunc)GetProcAddress(hIphlpapi, "GetExtendedTcpTable");
        g_GetExtendedUdpTable = (GetExtendedUdpTableFunc)GetProcAddress(hIphlpapi, "GetExtendedUdpTable");
    }

    g_iphlpapiLoaded = true;
}

namespace hindsight
{
    namespace network
    {

        // RAII wrapper for CRITICAL_SECTION
        class CSLock
        {
        public:
            explicit CSLock(CRITICAL_SECTION &cs) : m_cs(cs)
            {
                EnterCriticalSection(&m_cs);
            }
            ~CSLock()
            {
                LeaveCriticalSection(&m_cs);
            }
            CSLock(const CSLock &) = delete;
            CSLock &operator=(const CSLock &) = delete;

        private:
            CRITICAL_SECTION &m_cs;
        };

        // ============================================================================
        // Helper Functions
        // ============================================================================

        const char *tcpStateToString(TcpState state)
        {
            switch (state)
            {
            case TcpState::Closed:
                return "CLOSED";
            case TcpState::Listen:
                return "LISTEN";
            case TcpState::SynSent:
                return "SYN_SENT";
            case TcpState::SynReceived:
                return "SYN_RECEIVED";
            case TcpState::Established:
                return "ESTABLISHED";
            case TcpState::FinWait1:
                return "FIN_WAIT_1";
            case TcpState::FinWait2:
                return "FIN_WAIT_2";
            case TcpState::CloseWait:
                return "CLOSE_WAIT";
            case TcpState::Closing:
                return "CLOSING";
            case TcpState::LastAck:
                return "LAST_ACK";
            case TcpState::TimeWait:
                return "TIME_WAIT";
            case TcpState::DeleteTcb:
                return "DELETE_TCB";
            default:
                return "UNKNOWN";
            }
        }

        // ============================================================================
        // ConnectionKey Implementation
        // ============================================================================

        bool ConnectionKey::operator==(const ConnectionKey &other) const
        {
            if (protocol != other.protocol)
                return false;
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

        size_t ConnectionKeyHash::operator()(const ConnectionKey &key) const
        {
            // Simple FNV-1a hash
            size_t hash = 2166136261u;

            hash ^= key.protocol;
            hash *= 16777619u;

            hash ^= key.ipVersion;
            hash *= 16777619u;

            size_t addrLen = (key.ipVersion == 4) ? 4 : 16;
            for (size_t i = 0; i < addrLen; ++i)
            {
                hash ^= key.localAddr[i];
                hash *= 16777619u;
            }

            hash ^= (key.localPort & 0xFF);
            hash *= 16777619u;
            hash ^= ((key.localPort >> 8) & 0xFF);
            hash *= 16777619u;

            for (size_t i = 0; i < addrLen; ++i)
            {
                hash ^= key.remoteAddr[i];
                hash *= 16777619u;
            }

            hash ^= (key.remotePort & 0xFF);
            hash *= 16777619u;
            hash ^= ((key.remotePort >> 8) & 0xFF);
            hash *= 16777619u;

            return hash;
        }

        // ============================================================================
        // ProcessMapper Implementation
        // ============================================================================

        ProcessMapper::ProcessMapper(const ProcessMapperConfig &config)
            : m_config(config)
        {
            InitializeCriticalSection(&m_cs);
            m_lastConnectionRefresh = std::chrono::steady_clock::time_point();

            // Load IP Helper functions dynamically for MinGW compatibility
            loadIphlpapiFunctions();
        }

        ProcessMapper::~ProcessMapper()
        {
            DeleteCriticalSection(&m_cs);
        }

        uint32_t ProcessMapper::getProcessForConnection(
            uint8_t protocol,
            uint8_t ipVersion,
            const uint8_t *localAddr,
            uint16_t localPort,
            const uint8_t *remoteAddr,
            uint16_t remotePort)
        {
            if (protocol == IPPROTO_TCP)
            {
                return getTcpProcess(ipVersion, localAddr, localPort, remoteAddr, remotePort);
            }
            else if (protocol == IPPROTO_UDP)
            {
                return getUdpProcess(ipVersion, localAddr, localPort);
            }
            return 0;
        }

        uint32_t ProcessMapper::getTcpProcess(
            uint8_t ipVersion,
            const uint8_t *localAddr,
            uint16_t localPort,
            const uint8_t *remoteAddr,
            uint16_t remotePort)
        {
            CSLock lock(m_cs);

            // Refresh tables if needed
            if (!isConnectionCacheValid())
            {
                refreshConnectionTables();
            }

            // Build key
            ConnectionKey key;
            std::memset(&key, 0, sizeof(key));
            key.protocol = IPPROTO_TCP;
            key.ipVersion = ipVersion;
            key.localPort = localPort;
            key.remotePort = remotePort;

            size_t addrLen = (ipVersion == 4) ? 4 : 16;
            if (localAddr)
                std::memcpy(key.localAddr, localAddr, addrLen);
            if (remoteAddr)
                std::memcpy(key.remoteAddr, remoteAddr, addrLen);

            // Lookup
            auto it = m_connectionCache.find(key);
            if (it != m_connectionCache.end())
            {
                m_stats.cacheHits++;
                return it->second;
            }

            m_stats.cacheMisses++;
            return 0;
        }

        uint32_t ProcessMapper::getUdpProcess(
            uint8_t ipVersion,
            const uint8_t *localAddr,
            uint16_t localPort)
        {
            CSLock lock(m_cs);

            // Refresh tables if needed
            if (!isConnectionCacheValid())
            {
                refreshConnectionTables();
            }

            // Build key (UDP has no remote address in the table)
            ConnectionKey key;
            std::memset(&key, 0, sizeof(key));
            key.protocol = IPPROTO_UDP;
            key.ipVersion = ipVersion;
            key.localPort = localPort;

            size_t addrLen = (ipVersion == 4) ? 4 : 16;
            if (localAddr)
                std::memcpy(key.localAddr, localAddr, addrLen);

            // Lookup
            auto it = m_connectionCache.find(key);
            if (it != m_connectionCache.end())
            {
                m_stats.cacheHits++;
                return it->second;
            }

            // UDP wildcard: try with 0.0.0.0 or ::
            std::memset(key.localAddr, 0, 16);
            it = m_connectionCache.find(key);
            if (it != m_connectionCache.end())
            {
                m_stats.cacheHits++;
                return it->second;
            }

            m_stats.cacheMisses++;
            return 0;
        }

        ProcessInfo ProcessMapper::getProcessInfo(uint32_t pid)
        {
            if (pid == 0)
            {
                ProcessInfo info;
                info.pid = 0;
                info.name = "System Idle";
                return info;
            }

            if (pid == 4)
            {
                ProcessInfo info;
                info.pid = 4;
                info.name = "System";
                return info;
            }

            CSLock lock(m_cs);

            // Check cache
            auto it = m_processCache.find(pid);
            if (it != m_processCache.end() && isProcessCacheValid(it->second))
            {
                m_stats.cacheHits++;
                return it->second.info;
            }

            m_stats.cacheMisses++;

            // Query process info
            ProcessInfo info = queryProcessInfo(pid);

            // Cache result
            if (m_processCache.size() >= m_config.maxCachedProcesses)
            {
                // Remove oldest entry (simple strategy: just clear half)
                auto oldest = m_processCache.begin();
                for (size_t i = 0; i < m_config.maxCachedProcesses / 2 && oldest != m_processCache.end(); ++i)
                {
                    oldest = m_processCache.erase(oldest);
                }
            }

            CachedProcess cached;
            cached.info = info;
            cached.cacheTime = std::chrono::steady_clock::now();
            m_processCache[pid] = cached;

            return info;
        }

        std::string ProcessMapper::getProcessName(uint32_t pid)
        {
            return getProcessInfo(pid).name;
        }

        void ProcessMapper::refreshConnectionTables()
        {
            // Note: Called with lock held

            m_connectionCache.clear();

            refreshTcpTable4();
            refreshTcpTable6();
            refreshUdpTable4();
            refreshUdpTable6();

            m_lastConnectionRefresh = std::chrono::steady_clock::now();
            m_stats.tableRefreshes++;
        }

        void ProcessMapper::clearCaches()
        {
            CSLock lock(m_cs);
            m_connectionCache.clear();
            m_processCache.clear();
            m_lastConnectionRefresh = std::chrono::steady_clock::time_point();
        }

        ProcessMapper::Statistics ProcessMapper::getStatistics() const
        {
            CSLock lock(m_cs);
            return m_stats;
        }

        bool ProcessMapper::isConnectionCacheValid() const
        {
            if (m_lastConnectionRefresh == std::chrono::steady_clock::time_point())
            {
                return false;
            }

            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - m_lastConnectionRefresh);

            return elapsed.count() < static_cast<int64_t>(m_config.connectionCacheMs);
        }

        bool ProcessMapper::isProcessCacheValid(const CachedProcess &cached) const
        {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                now - cached.cacheTime);

            return elapsed.count() < static_cast<int64_t>(m_config.processCacheSeconds);
        }

        ProcessInfo ProcessMapper::queryProcessInfo(uint32_t pid)
        {
            ProcessInfo info;
            info.pid = pid;

            HANDLE hProcess = OpenProcess(
                PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
                FALSE,
                pid);

            if (hProcess == NULL)
            {
                info.name = "[Access Denied]";
                return info;
            }

            // Get process name using GetModuleFileNameEx (more compatible with MinGW)
            char processName[MAX_PATH] = {0};

            if (GetModuleFileNameExA(hProcess, NULL, processName, MAX_PATH) > 0)
            {
                info.path = processName;

                // Extract just the filename
                const char *lastSlash = strrchr(processName, '\\');
                if (lastSlash)
                {
                    info.name = lastSlash + 1;
                }
                else
                {
                    info.name = processName;
                }
            }
            else
            {
                // Fallback to GetModuleBaseName
                if (GetModuleBaseNameA(hProcess, NULL, processName, MAX_PATH) > 0)
                {
                    info.name = processName;
                }
                else
                {
                    info.name = "[Unknown]";
                }
            }

            CloseHandle(hProcess);
            return info;
        }

        void ProcessMapper::refreshTcpTable4()
        {
            if (!g_GetExtendedTcpTable)
                return;

            DWORD size = 0;
            g_GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);

            if (size == 0)
                return;

            std::vector<uint8_t> buffer(size);
            PMIB_TCPTABLE_OWNER_PID table = reinterpret_cast<PMIB_TCPTABLE_OWNER_PID>(buffer.data());

            if (g_GetExtendedTcpTable(table, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) != NO_ERROR)
            {
                return;
            }

            for (DWORD i = 0; i < table->dwNumEntries; ++i)
            {
                const MIB_TCPROW_OWNER_PID &row = table->table[i];

                ConnectionKey key;
                std::memset(&key, 0, sizeof(key));
                key.protocol = IPPROTO_TCP;
                key.ipVersion = 4;

                // IP addresses are in network byte order
                std::memcpy(key.localAddr, &row.dwLocalAddr, 4);
                key.localPort = ntohs(static_cast<uint16_t>(row.dwLocalPort));

                std::memcpy(key.remoteAddr, &row.dwRemoteAddr, 4);
                key.remotePort = ntohs(static_cast<uint16_t>(row.dwRemotePort));

                m_connectionCache[key] = row.dwOwningPid;
            }
        }

        void ProcessMapper::refreshTcpTable6()
        {
            if (!g_GetExtendedTcpTable)
                return;

            DWORD size = 0;
            g_GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_ALL, 0);

            if (size == 0)
                return;

            std::vector<uint8_t> buffer(size);
            PMIB_TCP6TABLE_OWNER_PID table = reinterpret_cast<PMIB_TCP6TABLE_OWNER_PID>(buffer.data());

            if (g_GetExtendedTcpTable(table, &size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_ALL, 0) != NO_ERROR)
            {
                return;
            }

            for (DWORD i = 0; i < table->dwNumEntries; ++i)
            {
                const MIB_TCP6ROW_OWNER_PID &row = table->table[i];

                ConnectionKey key;
                std::memset(&key, 0, sizeof(key));
                key.protocol = IPPROTO_TCP;
                key.ipVersion = 6;

                std::memcpy(key.localAddr, row.ucLocalAddr, 16);
                key.localPort = ntohs(static_cast<uint16_t>(row.dwLocalPort));

                std::memcpy(key.remoteAddr, row.ucRemoteAddr, 16);
                key.remotePort = ntohs(static_cast<uint16_t>(row.dwRemotePort));

                m_connectionCache[key] = row.dwOwningPid;
            }
        }

        void ProcessMapper::refreshUdpTable4()
        {
            if (!g_GetExtendedUdpTable)
                return;

            DWORD size = 0;
            g_GetExtendedUdpTable(nullptr, &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);

            if (size == 0)
                return;

            std::vector<uint8_t> buffer(size);
            PMIB_UDPTABLE_OWNER_PID table = reinterpret_cast<PMIB_UDPTABLE_OWNER_PID>(buffer.data());

            if (g_GetExtendedUdpTable(table, &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0) != NO_ERROR)
            {
                return;
            }

            for (DWORD i = 0; i < table->dwNumEntries; ++i)
            {
                const MIB_UDPROW_OWNER_PID &row = table->table[i];

                ConnectionKey key;
                std::memset(&key, 0, sizeof(key));
                key.protocol = IPPROTO_UDP;
                key.ipVersion = 4;

                std::memcpy(key.localAddr, &row.dwLocalAddr, 4);
                key.localPort = ntohs(static_cast<uint16_t>(row.dwLocalPort));

                m_connectionCache[key] = row.dwOwningPid;
            }
        }

        void ProcessMapper::refreshUdpTable6()
        {
            if (!g_GetExtendedUdpTable)
                return;

            DWORD size = 0;
            g_GetExtendedUdpTable(nullptr, &size, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0);

            if (size == 0)
                return;

            std::vector<uint8_t> buffer(size);
            PMIB_UDP6TABLE_OWNER_PID table = reinterpret_cast<PMIB_UDP6TABLE_OWNER_PID>(buffer.data());

            if (g_GetExtendedUdpTable(table, &size, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0) != NO_ERROR)
            {
                return;
            }

            for (DWORD i = 0; i < table->dwNumEntries; ++i)
            {
                const MIB_UDP6ROW_OWNER_PID &row = table->table[i];

                ConnectionKey key;
                std::memset(&key, 0, sizeof(key));
                key.protocol = IPPROTO_UDP;
                key.ipVersion = 6;

                std::memcpy(key.localAddr, row.ucLocalAddr, 16);
                key.localPort = ntohs(static_cast<uint16_t>(row.dwLocalPort));

                m_connectionCache[key] = row.dwOwningPid;
            }
        }

    } // namespace network
} // namespace hindsight
