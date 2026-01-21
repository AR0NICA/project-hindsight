/**
 * Project Hindsight - ETW Network Event Structures
 *
 * Defines the data structures for parsing TCP/IP and UDP events
 * from Event Tracing for Windows (ETW).
 *
 * References:
 * - Microsoft-Windows-TCPIP provider events
 * - Windows MOF class definitions for TcpIp and UdpIp
 */

#ifndef HINDSIGHT_ETW_EVENTS_H
#define HINDSIGHT_ETW_EVENTS_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>

#include <cstdint>
#include <string>
#include <array>

namespace hindsight
{
    namespace etw
    {

        // ============================================================================
        // ETW Provider GUIDs
        // ============================================================================

        /**
         * Microsoft-Windows-Kernel-Network provider GUID.
         * Used with NT Kernel Logger for TCP/IP events.
         */
        // {9A280AC0-C8E0-11D1-84E2-00C04FB998A2}
        static const GUID TcpIpProviderGuid = {
            0x9A280AC0, 0xC8E0, 0x11D1, {0x84, 0xE2, 0x00, 0xC0, 0x4F, 0xB9, 0x98, 0xA2}};

        /**
         * UDP/IP provider GUID.
         */
        // {BF3A50C5-A9C9-4988-A005-2DF0B7C80F80}
        static const GUID UdpIpProviderGuid = {
            0xBF3A50C5, 0xA9C9, 0x4988, {0xA0, 0x05, 0x2D, 0xF0, 0xB7, 0xC8, 0x0F, 0x80}};

        // ============================================================================
        // Event Type Constants
        // ============================================================================

        /**
         * TCP/IP event types (Opcode values).
         */
        namespace TcpEventType
        {
            // IPv4 events
            constexpr uint8_t SendIPv4 = 10;
            constexpr uint8_t RecvIPv4 = 11;
            constexpr uint8_t ConnectIPv4 = 12;
            constexpr uint8_t DisconnectIPv4 = 13;
            constexpr uint8_t RetransmitIPv4 = 14;
            constexpr uint8_t AcceptIPv4 = 15;
            constexpr uint8_t ReconnectIPv4 = 16;
            constexpr uint8_t TCPCopyIPv4 = 18;

            // IPv6 events
            constexpr uint8_t SendIPv6 = 26;
            constexpr uint8_t RecvIPv6 = 27;
            constexpr uint8_t ConnectIPv6 = 28;
            constexpr uint8_t DisconnectIPv6 = 29;
            constexpr uint8_t RetransmitIPv6 = 30;
            constexpr uint8_t AcceptIPv6 = 31;
            constexpr uint8_t ReconnectIPv6 = 32;
            constexpr uint8_t TCPCopyIPv6 = 34;
        }

        /**
         * UDP/IP event types (Opcode values).
         */
        namespace UdpEventType
        {
            // IPv4 events
            constexpr uint8_t SendIPv4 = 10;
            constexpr uint8_t RecvIPv4 = 11;
            constexpr uint8_t FailIPv4 = 17;

            // IPv6 events
            constexpr uint8_t SendIPv6 = 26;
            constexpr uint8_t RecvIPv6 = 27;
            constexpr uint8_t FailIPv6 = 33;
        }

        // ============================================================================
        // Raw ETW Event Structures (as received from ETW)
        // ============================================================================

#pragma pack(push, 1)

        /**
         * TcpIp_SendIPV4 - TCP send event for IPv4.
         * MOF class: TcpIp_SendIPV4
         */
        struct TcpIpSendIPv4
        {
            uint32_t PID;      // Process ID
            uint32_t size;     // Packet size in bytes
            uint32_t daddr;    // Destination IPv4 address
            uint32_t saddr;    // Source IPv4 address
            uint16_t dport;    // Destination port (network byte order)
            uint16_t sport;    // Source port (network byte order)
            uint32_t startime; // Send request start time (relative)
            uint32_t endtime;  // Send request end time (relative)
            uint32_t seqnum;   // TCP sequence number
            // Note: connid follows but is pointer-sized (4 or 8 bytes depending on arch)
        };

        /**
         * TcpIp_TypeGroup1 - Common structure for TCP receive, disconnect, retransmit.
         * MOF classes: TcpIp_TypeGroup1
         * Used for: RecvIPv4, DisconnectIPv4, RetransmitIPv4, ReconnectIPv4, TCPCopyIPv4
         */
        struct TcpIpTypeGroup1IPv4
        {
            uint32_t PID;    // Process ID
            uint32_t size;   // Packet size in bytes
            uint32_t daddr;  // Destination IPv4 address
            uint32_t saddr;  // Source IPv4 address
            uint16_t dport;  // Destination port
            uint16_t sport;  // Source port
            uint32_t seqnum; // TCP sequence number
            // connid follows (pointer-sized)
        };

        /**
         * TcpIp_TypeGroup2 - TCP connect/accept events for IPv4.
         * MOF classes: TcpIp_TypeGroup2
         * Used for: ConnectIPv4, AcceptIPv4
         */
        struct TcpIpTypeGroup2IPv4
        {
            uint32_t PID;        // Process ID
            uint32_t size;       // Packet size
            uint32_t daddr;      // Destination IPv4 address
            uint32_t saddr;      // Source IPv4 address
            uint16_t dport;      // Destination port
            uint16_t sport;      // Source port
            uint16_t mss;        // Maximum segment size
            uint16_t sackopt;    // SACK option
            uint16_t tsopt;      // Timestamp option
            uint16_t wsopt;      // Window scale option
            uint32_t rcvwin;     // Receive window
            int16_t rcvwinscale; // Receive window scale
            int16_t sndwinscale; // Send window scale
            uint32_t seqnum;     // Sequence number
            // connid follows (pointer-sized)
        };

        /**
         * TcpIp_SendIPV6 - TCP send event for IPv6.
         */
        struct TcpIpSendIPv6
        {
            uint32_t PID;      // Process ID
            uint32_t size;     // Packet size in bytes
            uint8_t daddr[16]; // Destination IPv6 address
            uint8_t saddr[16]; // Source IPv6 address
            uint16_t dport;    // Destination port
            uint16_t sport;    // Source port
            uint32_t startime; // Send request start time
            uint32_t endtime;  // Send request end time
            uint32_t seqnum;   // TCP sequence number
            // connid follows (pointer-sized)
        };

        /**
         * TcpIp_TypeGroup3 - Common structure for TCP IPv6 events.
         * Used for: RecvIPv6, DisconnectIPv6, RetransmitIPv6, ReconnectIPv6, TCPCopyIPv6
         */
        struct TcpIpTypeGroup3IPv6
        {
            uint32_t PID;      // Process ID
            uint32_t size;     // Packet size in bytes
            uint8_t daddr[16]; // Destination IPv6 address
            uint8_t saddr[16]; // Source IPv6 address
            uint16_t dport;    // Destination port
            uint16_t sport;    // Source port
            uint32_t seqnum;   // TCP sequence number
            // connid follows (pointer-sized)
        };

        /**
         * TcpIp_TypeGroup4 - TCP connect/accept events for IPv6.
         * Used for: ConnectIPv6, AcceptIPv6
         */
        struct TcpIpTypeGroup4IPv6
        {
            uint32_t PID;        // Process ID
            uint32_t size;       // Packet size
            uint8_t daddr[16];   // Destination IPv6 address
            uint8_t saddr[16];   // Source IPv6 address
            uint16_t dport;      // Destination port
            uint16_t sport;      // Source port
            uint16_t mss;        // Maximum segment size
            uint16_t sackopt;    // SACK option
            uint16_t tsopt;      // Timestamp option
            uint16_t wsopt;      // Window scale option
            uint32_t rcvwin;     // Receive window
            int16_t rcvwinscale; // Receive window scale
            int16_t sndwinscale; // Send window scale
            uint32_t seqnum;     // Sequence number
            // connid follows (pointer-sized)
        };

        /**
         * UdpIp_TypeGroup1 - UDP events for IPv4.
         * Used for: SendIPv4, RecvIPv4
         */
        struct UdpIpTypeGroup1IPv4
        {
            uint32_t PID;    // Process ID
            uint32_t size;   // Packet size in bytes
            uint32_t daddr;  // Destination IPv4 address
            uint32_t saddr;  // Source IPv4 address
            uint16_t dport;  // Destination port
            uint16_t sport;  // Source port
            uint32_t seqnum; // Sequence number (contextual)
            // connid follows (pointer-sized)
        };

        /**
         * UdpIp_TypeGroup2 - UDP events for IPv6.
         * Used for: SendIPv6, RecvIPv6
         */
        struct UdpIpTypeGroup2IPv6
        {
            uint32_t PID;      // Process ID
            uint32_t size;     // Packet size in bytes
            uint8_t daddr[16]; // Destination IPv6 address
            uint8_t saddr[16]; // Source IPv6 address
            uint16_t dport;    // Destination port
            uint16_t sport;    // Source port
            uint32_t seqnum;   // Sequence number (contextual)
            // connid follows (pointer-sized)
        };

#pragma pack(pop)

        // ============================================================================
        // Normalized Event Structures (application-level)
        // ============================================================================

        /**
         * IP version enumeration.
         */
        enum class IpVersion : uint8_t
        {
            IPv4 = 4,
            IPv6 = 6
        };

        /**
         * Network protocol enumeration.
         */
        enum class Protocol : uint8_t
        {
            TCP = 6,
            UDP = 17
        };

        /**
         * Network event direction.
         */
        enum class Direction : uint8_t
        {
            Send,
            Receive
        };

        /**
         * TCP connection event type.
         */
        enum class TcpEventKind : uint8_t
        {
            Send,
            Receive,
            Connect,
            Disconnect,
            Accept,
            Retransmit,
            Reconnect,
            TCPCopy,
            Unknown
        };

        /**
         * Unified IPv4/IPv6 address storage.
         */
        struct IpAddress
        {
            IpVersion version;
            union
            {
                uint32_t v4;    // IPv4 address (network byte order)
                uint8_t v6[16]; // IPv6 address
            } addr;

            IpAddress() : version(IpVersion::IPv4) { addr.v4 = 0; }

            /**
             * Converts the IP address to a human-readable string.
             */
            std::string toString() const;

            /**
             * Creates an IPv4 address.
             */
            static IpAddress fromIPv4(uint32_t addr);

            /**
             * Creates an IPv6 address.
             */
            static IpAddress fromIPv6(const uint8_t *addr);

            bool operator==(const IpAddress &other) const;
            bool operator!=(const IpAddress &other) const { return !(*this == other); }
        };

        /**
         * Normalized network event structure.
         * Provides a unified view of TCP and UDP events across IPv4/IPv6.
         */
        struct NetworkEvent
        {
            // Event metadata
            uint64_t timestamp;     // Event timestamp (100-ns intervals since boot)
            TcpEventKind eventKind; // Type of event
            Protocol protocol;      // TCP or UDP

            // Process information
            uint32_t processId; // Process ID

            // Addressing
            IpAddress localAddress;  // Local IP address
            IpAddress remoteAddress; // Remote IP address
            uint16_t localPort;      // Local port (host byte order)
            uint16_t remotePort;     // Remote port (host byte order)

            // Traffic data
            uint32_t size; // Packet/data size in bytes

            // Connection tracking
            uintptr_t connectionId;  // ETW connection identifier
            uint32_t sequenceNumber; // TCP sequence number

            // Default constructor
            NetworkEvent() : timestamp(0),
                             eventKind(TcpEventKind::Unknown),
                             protocol(Protocol::TCP),
                             processId(0),
                             localPort(0),
                             remotePort(0),
                             size(0),
                             connectionId(0),
                             sequenceNumber(0)
            {
            }

            /**
             * Returns the direction of this event (Send or Receive).
             */
            Direction getDirection() const
            {
                switch (eventKind)
                {
                case TcpEventKind::Send:
                case TcpEventKind::Connect:
                    return Direction::Send;
                default:
                    return Direction::Receive;
                }
            }

            /**
             * Returns true if this is a send event.
             */
            bool isSend() const
            {
                return eventKind == TcpEventKind::Send;
            }

            /**
             * Returns true if this is a receive event.
             */
            bool isReceive() const
            {
                return eventKind == TcpEventKind::Receive;
            }
        };

        // ============================================================================
        // Event Parsing Functions
        // ============================================================================

        /**
         * Determines the TcpEventKind from an ETW opcode.
         *
         * @param opcode The ETW event opcode
         * @return The corresponding TcpEventKind
         */
        inline TcpEventKind opcodeToEventKind(uint8_t opcode)
        {
            switch (opcode)
            {
            case TcpEventType::SendIPv4:
            case TcpEventType::SendIPv6:
                return TcpEventKind::Send;

            case TcpEventType::RecvIPv4:
            case TcpEventType::RecvIPv6:
                return TcpEventKind::Receive;

            case TcpEventType::ConnectIPv4:
            case TcpEventType::ConnectIPv6:
                return TcpEventKind::Connect;

            case TcpEventType::DisconnectIPv4:
            case TcpEventType::DisconnectIPv6:
                return TcpEventKind::Disconnect;

            case TcpEventType::AcceptIPv4:
            case TcpEventType::AcceptIPv6:
                return TcpEventKind::Accept;

            case TcpEventType::RetransmitIPv4:
            case TcpEventType::RetransmitIPv6:
                return TcpEventKind::Retransmit;

            case TcpEventType::ReconnectIPv4:
            case TcpEventType::ReconnectIPv6:
                return TcpEventKind::Reconnect;

            case TcpEventType::TCPCopyIPv4:
            case TcpEventType::TCPCopyIPv6:
                return TcpEventKind::TCPCopy;

            default:
                return TcpEventKind::Unknown;
            }
        }

        /**
         * Checks if the opcode represents an IPv6 event.
         *
         * @param opcode The ETW event opcode
         * @return true if IPv6, false if IPv4
         */
        inline bool isIPv6Opcode(uint8_t opcode)
        {
            return opcode >= 26;
        }

        /**
         * Checks if the opcode represents a TCP event (vs UDP).
         *
         * @param opcode The ETW event opcode
         * @param isTcpProvider true if from TCP provider, false if UDP provider
         * @return true if TCP event
         */
        inline bool isTcpEvent(uint8_t opcode, bool isTcpProvider)
        {
            return isTcpProvider; // Provider determines protocol
        }

    } // namespace etw
} // namespace hindsight

#endif // HINDSIGHT_ETW_EVENTS_H
