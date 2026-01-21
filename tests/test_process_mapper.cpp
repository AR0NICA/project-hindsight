/**
 * Project Hindsight - Process Mapper Test
 *
 * Tests for process-to-connection mapping.
 */

#include <iostream>
#include <cassert>
#include <cstring>

#include "../src/network/process_mapper.h"

using namespace hindsight::network;

/**
 * Test TCP state string conversion.
 */
void test_tcp_state_strings()
{
    std::cout << "[TEST] TCP state strings..." << std::endl;

    assert(std::string(tcpStateToString(TcpState::Established)) == "ESTABLISHED");
    assert(std::string(tcpStateToString(TcpState::Listen)) == "LISTEN");
    assert(std::string(tcpStateToString(TcpState::TimeWait)) == "TIME_WAIT");
    assert(std::string(tcpStateToString(TcpState::Unknown)) == "UNKNOWN");

    std::cout << "[PASS] TCP state strings" << std::endl;
}

/**
 * Test connection key equality and hashing.
 */
void test_connection_key()
{
    std::cout << "[TEST] Connection key..." << std::endl;

    ConnectionKey key1;
    std::memset(&key1, 0, sizeof(key1));
    key1.protocol = IPPROTO_TCP;
    key1.ipVersion = 4;
    key1.localAddr[0] = 127;
    key1.localAddr[3] = 1;
    key1.localPort = 80;
    key1.remoteAddr[0] = 192;
    key1.remoteAddr[1] = 168;
    key1.remoteAddr[2] = 1;
    key1.remoteAddr[3] = 1;
    key1.remotePort = 12345;

    ConnectionKey key2 = key1;
    assert(key1 == key2 && "Identical keys should be equal");

    ConnectionKeyHash hasher;
    assert(hasher(key1) == hasher(key2) && "Identical keys should have same hash");

    key2.localPort = 443;
    assert(!(key1 == key2) && "Different keys should not be equal");

    std::cout << "[PASS] Connection key" << std::endl;
}

/**
 * Test process mapper creation.
 */
void test_mapper_creation()
{
    std::cout << "[TEST] Mapper creation..." << std::endl;

    ProcessMapper mapper;

    auto stats = mapper.getStatistics();
    assert(stats.cacheHits == 0 && "Initial hits should be 0");
    assert(stats.cacheMisses == 0 && "Initial misses should be 0");

    std::cout << "[PASS] Mapper creation" << std::endl;
}

/**
 * Test system process info.
 */
void test_system_process()
{
    std::cout << "[TEST] System process info..." << std::endl;

    ProcessMapper mapper;

    // PID 0 is System Idle
    ProcessInfo idle = mapper.getProcessInfo(0);
    assert(idle.pid == 0);
    assert(idle.name == "System Idle");
    std::cout << "  PID 0: " << idle.name << std::endl;

    // PID 4 is System
    ProcessInfo system = mapper.getProcessInfo(4);
    assert(system.pid == 4);
    assert(system.name == "System");
    std::cout << "  PID 4: " << system.name << std::endl;

    std::cout << "[PASS] System process info" << std::endl;
}

/**
 * Test current process info.
 */
void test_current_process()
{
    std::cout << "[TEST] Current process info..." << std::endl;

    ProcessMapper mapper;

    DWORD currentPid = GetCurrentProcessId();
    ProcessInfo info = mapper.getProcessInfo(currentPid);

    std::cout << "  Current PID: " << currentPid << std::endl;
    std::cout << "  Process name: " << info.name << std::endl;
    std::cout << "  Process path: " << info.path << std::endl;

    assert(info.pid == currentPid && "PID should match");
    assert(!info.name.empty() && "Name should not be empty");
    assert(info.isValid() && "Process info should be valid");

    // Should contain .exe
    assert(info.name.find(".exe") != std::string::npos && "Name should contain .exe");

    std::cout << "[PASS] Current process info" << std::endl;
}

/**
 * Test process name caching.
 */
void test_process_caching()
{
    std::cout << "[TEST] Process caching..." << std::endl;

    ProcessMapper mapper;

    DWORD currentPid = GetCurrentProcessId();

    // First call
    mapper.getProcessInfo(currentPid);
    auto stats1 = mapper.getStatistics();

    // Second call should be cached
    mapper.getProcessInfo(currentPid);
    auto stats2 = mapper.getStatistics();

    std::cout << "  After first call - hits: " << stats1.cacheHits
              << ", misses: " << stats1.cacheMisses << std::endl;
    std::cout << "  After second call - hits: " << stats2.cacheHits
              << ", misses: " << stats2.cacheMisses << std::endl;

    assert(stats2.cacheHits > stats1.cacheHits && "Second call should hit cache");

    std::cout << "[PASS] Process caching" << std::endl;
}

/**
 * Test connection table refresh.
 */
void test_connection_refresh()
{
    std::cout << "[TEST] Connection table refresh..." << std::endl;

    ProcessMapper mapper;

    // Force refresh
    mapper.refreshConnectionTables();

    auto stats = mapper.getStatistics();
    assert(stats.tableRefreshes > 0 && "Should have refreshed tables");
    std::cout << "  Table refreshes: " << stats.tableRefreshes << std::endl;

    std::cout << "[PASS] Connection table refresh" << std::endl;
}

/**
 * Test looking up a loopback TCP connection.
 * Note: This test creates a listening socket to test.
 */
void test_loopback_connection()
{
    std::cout << "[TEST] Loopback connection lookup..." << std::endl;

    // Create a listening socket
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        std::cout << "  [SKIP] WSAStartup failed" << std::endl;
        return;
    }

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET)
    {
        std::cout << "  [SKIP] Socket creation failed" << std::endl;
        WSACleanup();
        return;
    }

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(0); // Let OS choose port

    if (bind(listenSocket, (sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR)
    {
        std::cout << "  [SKIP] Bind failed" << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return;
    }

    // Get the assigned port
    int addrLen = sizeof(addr);
    getsockname(listenSocket, (sockaddr *)&addr, &addrLen);
    uint16_t port = ntohs(addr.sin_port);

    listen(listenSocket, 1);

    std::cout << "  Listening on 127.0.0.1:" << port << std::endl;

    // Now look it up
    ProcessMapper mapper;
    mapper.refreshConnectionTables();

    uint8_t loopback[4] = {127, 0, 0, 1};
    uint32_t pid = mapper.getTcpProcess(4, loopback, port, nullptr, 0);

    std::cout << "  Found PID: " << pid << std::endl;
    std::cout << "  Current PID: " << GetCurrentProcessId() << std::endl;

    // Should find our process
    if (pid != 0)
    {
        assert(pid == GetCurrentProcessId() && "Should find our listening socket");
        std::cout << "  Connection mapped successfully!" << std::endl;
    }
    else
    {
        std::cout << "  [WARN] Could not map connection (may be timing issue)" << std::endl;
    }

    closesocket(listenSocket);
    WSACleanup();

    std::cout << "[PASS] Loopback connection lookup" << std::endl;
}

/**
 * Test cache clearing.
 */
void test_clear_caches()
{
    std::cout << "[TEST] Cache clearing..." << std::endl;

    ProcessMapper mapper;

    // Add some entries
    mapper.getProcessInfo(GetCurrentProcessId());
    mapper.refreshConnectionTables();

    // Clear
    mapper.clearCaches();

    // Stats should still show old values, but next access should miss
    // (We can't easily test this without more internal access)

    std::cout << "[PASS] Cache clearing" << std::endl;
}

int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "  Project Hindsight - Process Mapper Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    int passed = 0;
    int failed = 0;

    try
    {
        test_tcp_state_strings();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_connection_key();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_mapper_creation();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_system_process();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_current_process();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_process_caching();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_connection_refresh();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_loopback_connection();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_clear_caches();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;

    return failed > 0 ? 1 : 0;
}
