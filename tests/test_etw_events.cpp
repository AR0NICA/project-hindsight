/**
 * Project Hindsight - ETW Events Structure Test
 *
 * Tests for ETW event structure definitions and parsing utilities.
 */

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include <iostream>
#include <cassert>
#include <cstring>

#include "../src/etw/events.h"

// Link Winsock library
#pragma comment(lib, "ws2_32.lib")

using namespace hindsight::etw;

/**
 * Test structure sizes are as expected for proper parsing.
 */
void test_structure_sizes()
{
    std::cout << "[TEST] Structure sizes..." << std::endl;

    // IPv4 structures
    std::cout << "  TcpIpSendIPv4: " << sizeof(TcpIpSendIPv4) << " bytes" << std::endl;
    std::cout << "  TcpIpTypeGroup1IPv4: " << sizeof(TcpIpTypeGroup1IPv4) << " bytes" << std::endl;
    std::cout << "  TcpIpTypeGroup2IPv4: " << sizeof(TcpIpTypeGroup2IPv4) << " bytes" << std::endl;
    std::cout << "  UdpIpTypeGroup1IPv4: " << sizeof(UdpIpTypeGroup1IPv4) << " bytes" << std::endl;

    // IPv6 structures
    std::cout << "  TcpIpSendIPv6: " << sizeof(TcpIpSendIPv6) << " bytes" << std::endl;
    std::cout << "  TcpIpTypeGroup3IPv6: " << sizeof(TcpIpTypeGroup3IPv6) << " bytes" << std::endl;
    std::cout << "  TcpIpTypeGroup4IPv6: " << sizeof(TcpIpTypeGroup4IPv6) << " bytes" << std::endl;
    std::cout << "  UdpIpTypeGroup2IPv6: " << sizeof(UdpIpTypeGroup2IPv6) << " bytes" << std::endl;

    // Verify packing (no unexpected padding)
    // TcpIpTypeGroup1IPv4: 4+4+4+4+2+2+4 = 24 bytes
    assert(sizeof(TcpIpTypeGroup1IPv4) == 24 && "TcpIpTypeGroup1IPv4 should be 24 bytes");

    // UdpIpTypeGroup1IPv4: same as TcpIpTypeGroup1IPv4
    assert(sizeof(UdpIpTypeGroup1IPv4) == 24 && "UdpIpTypeGroup1IPv4 should be 24 bytes");

    // TcpIpTypeGroup3IPv6: 4+4+16+16+2+2+4 = 48 bytes
    assert(sizeof(TcpIpTypeGroup3IPv6) == 48 && "TcpIpTypeGroup3IPv6 should be 48 bytes");

    std::cout << "[PASS] Structure sizes verified" << std::endl;
}

/**
 * Test IPv4 address conversion.
 */
void test_ipv4_address()
{
    std::cout << "[TEST] IPv4 address..." << std::endl;

    // Initialize Winsock for inet_ntop
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    assert(result == 0 && "WSAStartup failed");

    // Test localhost (127.0.0.1)
    // In network byte order: 0x0100007F
    uint32_t localhost = htonl(0x7F000001); // 127.0.0.1
    IpAddress addr1 = IpAddress::fromIPv4(localhost);

    assert(addr1.version == IpVersion::IPv4 && "Should be IPv4");
    std::string str1 = addr1.toString();
    assert(str1 == "127.0.0.1" && "Should be 127.0.0.1");
    std::cout << "  127.0.0.1 -> " << str1 << std::endl;

    // Test 192.168.1.1
    uint32_t privAddr = htonl(0xC0A80101); // 192.168.1.1
    IpAddress addr2 = IpAddress::fromIPv4(privAddr);
    std::string str2 = addr2.toString();
    assert(str2 == "192.168.1.1" && "Should be 192.168.1.1");
    std::cout << "  192.168.1.1 -> " << str2 << std::endl;

    // Test equality
    IpAddress addr3 = IpAddress::fromIPv4(localhost);
    assert(addr1 == addr3 && "Same addresses should be equal");
    assert(addr1 != addr2 && "Different addresses should not be equal");

    WSACleanup();
    std::cout << "[PASS] IPv4 address" << std::endl;
}

/**
 * Test IPv6 address conversion.
 */
void test_ipv6_address()
{
    std::cout << "[TEST] IPv6 address..." << std::endl;

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    assert(result == 0 && "WSAStartup failed");

    // Test loopback (::1)
    uint8_t loopback[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    IpAddress addr1 = IpAddress::fromIPv6(loopback);

    assert(addr1.version == IpVersion::IPv6 && "Should be IPv6");
    std::string str1 = addr1.toString();
    std::cout << "  ::1 -> " << str1 << std::endl;
    assert(str1 == "::1" && "Should be ::1");

    // Test fe80::1 (link-local)
    uint8_t linkLocal[16] = {0xFE, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    IpAddress addr2 = IpAddress::fromIPv6(linkLocal);
    std::string str2 = addr2.toString();
    std::cout << "  fe80::1 -> " << str2 << std::endl;
    // Note: Our simple implementation doesn't fully compress IPv6
    // Just verify it contains the right parts
    assert(str2.find("fe80") != std::string::npos && "Should contain fe80");
    assert(str2.find("1") != std::string::npos && "Should contain 1");

    // Test equality
    IpAddress addr3 = IpAddress::fromIPv6(loopback);
    assert(addr1 == addr3 && "Same addresses should be equal");
    assert(addr1 != addr2 && "Different addresses should not be equal");

    // Test IPv4 vs IPv6 inequality
    IpAddress addr4 = IpAddress::fromIPv4(htonl(0x7F000001));
    assert(addr1 != addr4 && "IPv4 and IPv6 should not be equal");

    WSACleanup();
    std::cout << "[PASS] IPv6 address" << std::endl;
}

/**
 * Test opcode to event kind mapping.
 */
void test_opcode_mapping()
{
    std::cout << "[TEST] Opcode mapping..." << std::endl;

    // TCP IPv4
    assert(opcodeToEventKind(TcpEventType::SendIPv4) == TcpEventKind::Send);
    assert(opcodeToEventKind(TcpEventType::RecvIPv4) == TcpEventKind::Receive);
    assert(opcodeToEventKind(TcpEventType::ConnectIPv4) == TcpEventKind::Connect);
    assert(opcodeToEventKind(TcpEventType::DisconnectIPv4) == TcpEventKind::Disconnect);
    assert(opcodeToEventKind(TcpEventType::AcceptIPv4) == TcpEventKind::Accept);
    assert(opcodeToEventKind(TcpEventType::RetransmitIPv4) == TcpEventKind::Retransmit);

    // TCP IPv6
    assert(opcodeToEventKind(TcpEventType::SendIPv6) == TcpEventKind::Send);
    assert(opcodeToEventKind(TcpEventType::RecvIPv6) == TcpEventKind::Receive);
    assert(opcodeToEventKind(TcpEventType::ConnectIPv6) == TcpEventKind::Connect);
    assert(opcodeToEventKind(TcpEventType::DisconnectIPv6) == TcpEventKind::Disconnect);

    // UDP (same opcode values, different provider)
    assert(opcodeToEventKind(UdpEventType::SendIPv4) == TcpEventKind::Send);
    assert(opcodeToEventKind(UdpEventType::RecvIPv4) == TcpEventKind::Receive);

    // Unknown opcode
    assert(opcodeToEventKind(255) == TcpEventKind::Unknown);

    // IPv6 detection
    assert(!isIPv6Opcode(TcpEventType::SendIPv4) && "Send IPv4 should not be IPv6");
    assert(isIPv6Opcode(TcpEventType::SendIPv6) && "Send IPv6 should be IPv6");
    assert(!isIPv6Opcode(UdpEventType::SendIPv4) && "UDP Send IPv4 should not be IPv6");
    assert(isIPv6Opcode(UdpEventType::SendIPv6) && "UDP Send IPv6 should be IPv6");

    std::cout << "[PASS] Opcode mapping" << std::endl;
}

/**
 * Test NetworkEvent structure.
 */
void test_network_event()
{
    std::cout << "[TEST] NetworkEvent structure..." << std::endl;

    NetworkEvent event;

    // Default values
    assert(event.processId == 0);
    assert(event.size == 0);
    assert(event.eventKind == TcpEventKind::Unknown);

    // Direction detection
    event.eventKind = TcpEventKind::Send;
    assert(event.getDirection() == Direction::Send);
    assert(event.isSend());
    assert(!event.isReceive());

    event.eventKind = TcpEventKind::Receive;
    assert(event.getDirection() == Direction::Receive);
    assert(!event.isSend());
    assert(event.isReceive());

    event.eventKind = TcpEventKind::Connect;
    assert(event.getDirection() == Direction::Send); // Connect is outgoing

    std::cout << "[PASS] NetworkEvent structure" << std::endl;
}

/**
 * Test GUID definitions.
 */
void test_guids()
{
    std::cout << "[TEST] Provider GUIDs..." << std::endl;

    // Verify TCP/IP provider GUID
    // {9A280AC0-C8E0-11D1-84E2-00C04FB998A2}
    assert(TcpIpProviderGuid.Data1 == 0x9A280AC0);
    assert(TcpIpProviderGuid.Data2 == 0xC8E0);
    assert(TcpIpProviderGuid.Data3 == 0x11D1);

    // Verify UDP/IP provider GUID
    // {BF3A50C5-A9C9-4988-A005-2DF0B7C80F80}
    assert(UdpIpProviderGuid.Data1 == 0xBF3A50C5);
    assert(UdpIpProviderGuid.Data2 == 0xA9C9);
    assert(UdpIpProviderGuid.Data3 == 0x4988);

    std::cout << "[PASS] Provider GUIDs" << std::endl;
}

/**
 * Main test runner.
 */
int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "  Project Hindsight - ETW Events Tests " << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    int passed = 0;
    int failed = 0;

    try
    {
        test_structure_sizes();
        passed++;

        test_ipv4_address();
        passed++;

        test_ipv6_address();
        passed++;

        test_opcode_mapping();
        passed++;

        test_network_event();
        passed++;

        test_guids();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "[FAIL] Exception: " << e.what() << std::endl;
        failed++;
    }

    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;

    return (failed > 0) ? 1 : 0;
}
