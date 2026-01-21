/**
 * Project Hindsight - ETW Session Test
 *
 * Tests for ETW session management.
 * Note: Full functionality tests require administrator privileges.
 */

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <Windows.h>

#include <iostream>
#include <cassert>
#include <atomic>

#include "../src/etw/session.h"

using namespace hindsight::etw;

/**
 * Test session configuration defaults.
 */
void test_session_config()
{
    std::cout << "[TEST] Session configuration..." << std::endl;

    SessionConfig config = SessionConfig::defaultConfig();

    assert(config.bufferSizeKB > 0 && "Buffer size should be positive");
    assert(config.minBuffers > 0 && "Min buffers should be positive");
    assert(config.maxBuffers >= config.minBuffers && "Max buffers should be >= min");
    assert(!config.sessionName.empty() && "Session name should not be empty");

    std::cout << "  Session name: ";
    std::wcout << config.sessionName << std::endl;
    std::cout << "  Buffer size: " << config.bufferSizeKB << " KB" << std::endl;
    std::cout << "  Buffers: " << config.minBuffers << " - " << config.maxBuffers << std::endl;

    std::cout << "[PASS] Session configuration" << std::endl;
}

/**
 * Test admin privilege detection.
 */
void test_admin_check()
{
    std::cout << "[TEST] Admin privilege check..." << std::endl;

    bool isAdmin = isRunningAsAdmin();
    std::cout << "  Running as admin: " << (isAdmin ? "YES" : "NO") << std::endl;

    // Function should return without crashing
    std::cout << "[PASS] Admin privilege check" << std::endl;
}

/**
 * Test error string conversion.
 */
void test_error_strings()
{
    std::cout << "[TEST] Error string conversion..." << std::endl;

    assert(getEtwErrorString(ERROR_SUCCESS) == "Success");
    assert(getEtwErrorString(ERROR_ACCESS_DENIED).find("denied") != std::string::npos);
    assert(getEtwErrorString(ERROR_ALREADY_EXISTS).find("exists") != std::string::npos);

    // Unknown error should still return something
    std::string unknownError = getEtwErrorString(99999);
    assert(!unknownError.empty() && "Unknown error should return non-empty string");
    std::cout << "  Unknown error (99999): " << unknownError << std::endl;

    std::cout << "[PASS] Error string conversion" << std::endl;
}

/**
 * Test session creation and destruction.
 */
void test_session_lifecycle()
{
    std::cout << "[TEST] Session lifecycle..." << std::endl;

    // Create session with default config
    EtwSession session;

    assert(!session.isRunning() && "Session should not be running initially");

    // Try to start without callback - should fail
    bool started = session.start();
    assert(!started && "Should fail without callback");
    std::cout << "  No callback error: " << session.getLastError() << std::endl;

    // Set a dummy callback
    std::atomic<int> eventCount{0};
    session.setEventCallback([&eventCount](const NetworkEvent &event)
                             { eventCount++; });

    // Try to start - may fail without admin
    started = session.start();

    if (!started)
    {
        std::cout << "  Start error (expected without admin): " << session.getLastError() << std::endl;

        // Verify it's an expected error
        std::string error = session.getLastError();
        bool expectedError = (error.find("admin") != std::string::npos) ||
                             (error.find("Admin") != std::string::npos) ||
                             (error.find("denied") != std::string::npos) ||
                             (error.find("privilege") != std::string::npos);

        if (!isRunningAsAdmin())
        {
            assert(expectedError && "Should fail with privilege-related error");
        }
    }
    else
    {
        // Session started successfully (running as admin)
        std::cout << "  Session started successfully" << std::endl;
        assert(session.isRunning() && "Session should be running");

        // Let it run for a moment to capture some events
        std::cout << "  Capturing events for 2 seconds..." << std::endl;
        Sleep(2000); // Windows Sleep function (milliseconds)

        // Stop session
        session.stop();
        assert(!session.isRunning() && "Session should not be running after stop");

        // Check statistics
        auto stats = session.getStatistics();
        std::cout << "  Events processed: " << stats.eventsProcessed << std::endl;
        std::cout << "  Bytes processed: " << stats.bytesProcessed << std::endl;
        std::cout << "  Buffers processed: " << stats.buffersProcessed << std::endl;
        std::cout << "  Callback invocations: " << eventCount << std::endl;
    }

    std::cout << "[PASS] Session lifecycle" << std::endl;
}

/**
 * Test session move semantics.
 */
void test_move_semantics()
{
    std::cout << "[TEST] Move semantics..." << std::endl;

    EtwSession session1;
    session1.setEventCallback([](const NetworkEvent &) {});

    // Move construct
    EtwSession session2(std::move(session1));

    // Move assign
    EtwSession session3;
    session3 = std::move(session2);

    // Should not crash
    assert(!session3.isRunning() && "Moved session should not be running");

    std::cout << "[PASS] Move semantics" << std::endl;
}

/**
 * Main test runner.
 */
int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "  Project Hindsight - ETW Session Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    // Initialize Winsock (needed for some functions)
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);

    int passed = 0;
    int failed = 0;

    try
    {
        test_session_config();
        passed++;

        test_admin_check();
        passed++;

        test_error_strings();
        passed++;

        test_session_lifecycle();
        passed++;

        test_move_semantics();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "[FAIL] Exception: " << e.what() << std::endl;
        failed++;
    }

    WSACleanup();

    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;

    return (failed > 0) ? 1 : 0;
}
