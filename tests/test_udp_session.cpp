/**
 * Project Hindsight - UDP Session Manager Test
 *
 * Tests for UDP virtual session management.
 */

#include <iostream>
#include <cassert>
#include <cstring>
#include <vector>
#include <atomic>

#include "../src/network/udp_session.h"

using namespace hindsight::network;

/**
 * Test session key equality and hashing.
 */
void test_session_key()
{
    std::cout << "[TEST] Session key equality and hashing..." << std::endl;

    // Create two identical keys
    UdpSessionKey key1;
    std::memset(&key1, 0, sizeof(key1));
    key1.ipVersion = 4;
    key1.localAddr[0] = 192;
    key1.localAddr[1] = 168;
    key1.localAddr[2] = 1;
    key1.localAddr[3] = 100;
    key1.localPort = 12345;
    key1.remoteAddr[0] = 8;
    key1.remoteAddr[1] = 8;
    key1.remoteAddr[2] = 8;
    key1.remoteAddr[3] = 8;
    key1.remotePort = 53;

    UdpSessionKey key2 = key1;

    assert(key1 == key2 && "Identical keys should be equal");

    UdpSessionKeyHash hasher;
    assert(hasher(key1) == hasher(key2) && "Identical keys should have same hash");

    // Different port should produce different key
    key2.remotePort = 54;
    assert(!(key1 == key2) && "Different ports should not be equal");
    assert(hasher(key1) != hasher(key2) && "Different keys should have different hash");

    std::cout << "  Key1: " << key1.toString() << std::endl;

    std::cout << "[PASS] Session key equality and hashing" << std::endl;
}

/**
 * Test IPv6 session key.
 */
void test_ipv6_key()
{
    std::cout << "[TEST] IPv6 session key..." << std::endl;

    UdpSessionKey key;
    std::memset(&key, 0, sizeof(key));
    key.ipVersion = 6;

    // ::1 (loopback)
    key.localAddr[15] = 1;
    key.localPort = 5000;

    // 2001:4860:4860::8888 (Google DNS)
    key.remoteAddr[0] = 0x20;
    key.remoteAddr[1] = 0x01;
    key.remoteAddr[2] = 0x48;
    key.remoteAddr[3] = 0x60;
    key.remoteAddr[4] = 0x48;
    key.remoteAddr[5] = 0x60;
    key.remoteAddr[14] = 0x88;
    key.remoteAddr[15] = 0x88;
    key.remotePort = 53;

    std::string keyStr = key.toString();
    std::cout << "  IPv6 Key: " << keyStr << std::endl;

    assert(keyStr.find(":") != std::string::npos && "IPv6 should have colons");

    // Hash should work for IPv6
    UdpSessionKeyHash hasher;
    size_t hash = hasher(key);
    assert(hash != 0 && "Hash should be non-zero");

    std::cout << "[PASS] IPv6 session key" << std::endl;
}

/**
 * Test basic packet recording.
 */
void test_packet_recording()
{
    std::cout << "[TEST] Packet recording..." << std::endl;

    UdpSessionManager manager;

    assert(manager.getSessionCount() == 0 && "Should start with no sessions");

    // Record an outgoing packet
    uint8_t srcAddr[4] = {192, 168, 1, 100};
    uint8_t dstAddr[4] = {8, 8, 8, 8};

    manager.recordPacket(4, srcAddr, 12345, dstAddr, 53, 64, true, 1234);

    assert(manager.getSessionCount() == 1 && "Should have one session");

    // Record a response
    manager.recordPacket(4, dstAddr, 53, srcAddr, 12345, 128, false, 1234);

    assert(manager.getSessionCount() == 1 && "Should still have one session");

    // Check aggregate stats
    UdpSessionStats stats = manager.getAggregateStats();
    std::cout << "  Packets sent: " << stats.packetsSent << std::endl;
    std::cout << "  Packets recv: " << stats.packetsReceived << std::endl;
    std::cout << "  Bytes sent: " << stats.bytesSent << std::endl;
    std::cout << "  Bytes recv: " << stats.bytesReceived << std::endl;
    assert(stats.packetsSent == 1 && "Should have 1 sent packet");
    assert(stats.packetsReceived == 1 && "Should have 1 received packet");
    assert(stats.bytesSent == 64 && "Should have 64 bytes sent");
    assert(stats.bytesReceived == 128 && "Should have 128 bytes received");

    std::cout << "  Total packets: " << stats.totalPackets() << std::endl;
    std::cout << "  Total bytes: " << stats.totalBytes() << std::endl;

    std::cout << "[PASS] Packet recording" << std::endl;
}

/**
 * Test session callback.
 */
void test_session_callback()
{
    std::cout << "[TEST] Session callback..." << std::endl;

    UdpSessionManager manager;

    std::atomic<int> createCount{0};
    std::atomic<int> updateCount{0};
    std::atomic<int> expireCount{0};

    manager.setSessionCallback([&](UdpSessionEvent event, const UdpSession &session)
                               {
        switch (event) {
            case UdpSessionEvent::Created:
                createCount++;
                break;
            case UdpSessionEvent::Updated:
                updateCount++;
                break;
            case UdpSessionEvent::Expired:
                expireCount++;
                break;
        } });

    uint8_t srcAddr[4] = {10, 0, 0, 1};
    uint8_t dstAddr[4] = {10, 0, 0, 2};

    // First packet creates session
    manager.recordPacket(4, srcAddr, 1000, dstAddr, 2000, 100, true);
    assert(createCount == 1 && "Should have 1 create callback");
    assert(updateCount == 0 && "Should have 0 update callbacks");

    // Second packet updates session
    manager.recordPacket(4, srcAddr, 1000, dstAddr, 2000, 100, true);
    assert(createCount == 1 && "Should still have 1 create callback");
    assert(updateCount == 1 && "Should have 1 update callback");

    // Different endpoints create new session
    manager.recordPacket(4, srcAddr, 1001, dstAddr, 2000, 100, true);
    assert(createCount == 2 && "Should have 2 create callbacks");

    std::cout << "  Creates: " << createCount << std::endl;
    std::cout << "  Updates: " << updateCount << std::endl;

    std::cout << "[PASS] Session callback" << std::endl;
}

/**
 * Test session normalization.
 */
void test_normalization()
{
    std::cout << "[TEST] Session normalization..." << std::endl;

    UdpSessionManager manager;

    uint8_t addrA[4] = {1, 1, 1, 1};
    uint8_t addrB[4] = {2, 2, 2, 2};

    // Record packet from A to B
    manager.recordPacket(4, addrA, 100, addrB, 200, 50, true);

    // Record packet from B to A (reverse direction)
    manager.recordPacket(4, addrB, 200, addrA, 100, 50, true);

    // Should be the same session
    assert(manager.getSessionCount() == 1 && "Reversed packets should be same session");

    auto sessions = manager.getActiveSessions();
    assert(sessions.size() == 1 && "Should have one session");

    // Both should count as sent (from the perspective of whoever initiated)
    UdpSessionStats stats = manager.getAggregateStats();
    std::cout << "  Packets sent: " << stats.packetsSent << std::endl;
    std::cout << "  Packets received: " << stats.packetsReceived << std::endl;

    std::cout << "[PASS] Session normalization" << std::endl;
}

/**
 * Test session timeout and cleanup.
 */
void test_session_cleanup()
{
    std::cout << "[TEST] Session cleanup..." << std::endl;

    // Very short timeout for testing
    UdpSessionConfig config;
    config.timeoutSeconds = 1; // 1 second timeout

    UdpSessionManager manager(config);

    std::atomic<int> expireCount{0};
    manager.setSessionCallback([&](UdpSessionEvent event, const UdpSession &session)
                               {
        if (event == UdpSessionEvent::Expired) {
            expireCount++;
        } });

    uint8_t srcAddr[4] = {10, 0, 0, 1};
    uint8_t dstAddr[4] = {10, 0, 0, 2};

    // Create a session
    manager.recordPacket(4, srcAddr, 1000, dstAddr, 2000, 100, true);
    assert(manager.getSessionCount() == 1 && "Should have one session");

    // Cleanup immediately (should not expire)
    size_t cleaned = manager.cleanupExpiredSessions();
    assert(cleaned == 0 && "Should not expire immediately");

    // Wait for timeout
    std::cout << "  Waiting 1.5 seconds for timeout..." << std::endl;
    Sleep(1500); // Windows Sleep in milliseconds

    // Now cleanup should expire the session
    cleaned = manager.cleanupExpiredSessions();
    assert(cleaned == 1 && "Should expire one session");
    assert(manager.getSessionCount() == 0 && "Should have no sessions");
    assert(expireCount == 1 && "Should have 1 expire callback");

    std::cout << "[PASS] Session cleanup" << std::endl;
}

/**
 * Test max sessions limit.
 */
void test_max_sessions()
{
    std::cout << "[TEST] Max sessions limit..." << std::endl;

    UdpSessionConfig config;
    config.maxSessions = 5;

    UdpSessionManager manager(config);

    uint8_t srcAddr[4] = {10, 0, 0, 1};

    // Create 10 sessions (only 5 should be tracked)
    for (int i = 0; i < 10; ++i)
    {
        uint8_t dstAddr[4] = {10, 0, 0, static_cast<uint8_t>(i + 2)};
        manager.recordPacket(4, srcAddr, 1000, dstAddr, 2000, 100, true);
    }

    assert(manager.getSessionCount() == 5 && "Should be limited to 5 sessions");

    std::cout << "  Session count: " << manager.getSessionCount() << std::endl;

    std::cout << "[PASS] Max sessions limit" << std::endl;
}

/**
 * Test session retrieval.
 */
void test_session_retrieval()
{
    std::cout << "[TEST] Session retrieval..." << std::endl;

    UdpSessionManager manager;

    uint8_t srcAddr[4] = {192, 168, 1, 1};
    uint8_t dstAddr[4] = {8, 8, 8, 8};

    // Record multiple packets
    manager.recordPacket(4, srcAddr, 5000, dstAddr, 53, 64, true, 1000);
    manager.recordPacket(4, dstAddr, 53, srcAddr, 5000, 256, false, 1000);
    manager.recordPacket(4, srcAddr, 5000, dstAddr, 53, 32, true, 1000);

    // Get all sessions
    auto sessions = manager.getActiveSessions();
    assert(sessions.size() == 1 && "Should have one session");

    const UdpSession &session = sessions[0];
    std::cout << "  Key: " << session.key.toString() << std::endl;
    std::cout << "  Process ID: " << session.processId << std::endl;
    std::cout << "  Packets sent: " << session.stats.packetsSent << std::endl;
    std::cout << "  Packets received: " << session.stats.packetsReceived << std::endl;
    std::cout << "  Bytes sent: " << session.stats.bytesSent << std::endl;
    std::cout << "  Bytes received: " << session.stats.bytesReceived << std::endl;
    std::cout << "  Duration: " << session.durationSeconds() << "s" << std::endl;

    assert(session.stats.packetsSent == 2 && "Should have 2 sent packets");
    assert(session.stats.packetsReceived == 1 && "Should have 1 received packet");
    assert(session.stats.bytesSent == 96 && "Should have 96 bytes sent");
    assert(session.stats.bytesReceived == 256 && "Should have 256 bytes received");
    assert(session.processId == 1000 && "Process ID should be 1000");

    std::cout << "[PASS] Session retrieval" << std::endl;
}

/**
 * Test clear function.
 */
void test_clear()
{
    std::cout << "[TEST] Clear sessions..." << std::endl;

    UdpSessionManager manager;

    uint8_t srcAddr[4] = {10, 0, 0, 1};

    // Create several sessions
    for (int i = 0; i < 5; ++i)
    {
        uint8_t dstAddr[4] = {10, 0, 0, static_cast<uint8_t>(i + 2)};
        manager.recordPacket(4, srcAddr, 1000, dstAddr, 2000, 100, true);
    }

    assert(manager.getSessionCount() == 5 && "Should have 5 sessions");

    manager.clear();

    assert(manager.getSessionCount() == 0 && "Should have 0 sessions after clear");

    UdpSessionStats stats = manager.getAggregateStats();
    assert(stats.totalPackets() == 0 && "Aggregate stats should be cleared");

    std::cout << "[PASS] Clear sessions" << std::endl;
}

int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "  Project Hindsight - UDP Session Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    int passed = 0;
    int failed = 0;

    try
    {
        test_session_key();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_ipv6_key();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_packet_recording();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_session_callback();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_normalization();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_session_cleanup();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_max_sessions();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_session_retrieval();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAILED: " << e.what() << std::endl;
        failed++;
    }

    try
    {
        test_clear();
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
