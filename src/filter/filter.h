/**
 * Project Hindsight - Filter Engine
 *
 * Provides filtering capabilities for network events.
 * Supports filtering by process, IP address, port, protocol.
 */

#ifndef HINDSIGHT_FILTER_H
#define HINDSIGHT_FILTER_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <Windows.h>

#include <string>
#include <vector>
#include <cstdint>
#include <regex>

namespace hindsight
{
    namespace filter
    {

        /**
         * Protocol filter values.
         */
        enum class Protocol : uint8_t
        {
            Any = 0,
            Tcp = 1,
            Udp = 2
        };

        /**
         * IP version filter values.
         */
        enum class IpVersion : uint8_t
        {
            Any = 0,
            IPv4 = 4,
            IPv6 = 6
        };

        /**
         * Direction filter values.
         */
        enum class Direction : uint8_t
        {
            Any = 0,
            Inbound = 1,
            Outbound = 2
        };

        /**
         * Port range for filtering.
         */
        struct PortRange
        {
            uint16_t min = 0;
            uint16_t max = 65535;

            bool contains(uint16_t port) const
            {
                return port >= min && port <= max;
            }

            static PortRange any()
            {
                return PortRange{0, 65535};
            }

            static PortRange single(uint16_t port)
            {
                return PortRange{port, port};
            }

            static PortRange range(uint16_t minPort, uint16_t maxPort)
            {
                return PortRange{minPort, maxPort};
            }
        };

        /**
         * IP address pattern for filtering.
         * Supports exact match, prefix match (CIDR), and wildcard.
         */
        struct IpPattern
        {
            uint8_t address[16] = {0};
            uint8_t prefixLength = 0; // 0 = exact match or any, 1-32 for IPv4, 1-128 for IPv6
            uint8_t ipVersion = 0;    // 0 = any, 4 = IPv4, 6 = IPv6
            bool matchAny = true;     // If true, matches any address

            static IpPattern any();
            static IpPattern exact(const uint8_t *addr, uint8_t version);
            static IpPattern cidr(const uint8_t *addr, uint8_t version, uint8_t prefix);

            // Parse from string like "192.168.1.0/24" or "192.168.1.100"
            static bool parse(const std::string &str, IpPattern &outPattern);

            bool matches(const uint8_t *addr, uint8_t version) const;

            std::string toString() const;
        };

        /**
         * Filter configuration.
         * All conditions must match for an event to pass the filter.
         */
        struct FilterConfig
        {
            // Process filter
            std::vector<uint32_t> includePids; // Empty = all PIDs
            std::vector<uint32_t> excludePids; // PIDs to exclude
            std::string processNamePattern;    // Regex pattern for process name

            // Protocol filter
            Protocol protocol = Protocol::Any;
            IpVersion ipVersion = IpVersion::Any;
            Direction direction = Direction::Any;

            // Port filter
            std::vector<PortRange> localPorts;  // Empty = all ports
            std::vector<PortRange> remotePorts; // Empty = all ports

            // Address filter
            IpPattern localAddress = IpPattern::any();
            IpPattern remoteAddress = IpPattern::any();

            // Size filter
            uint32_t minSize = 0;
            uint32_t maxSize = UINT32_MAX;

            // Active filter flag
            bool enabled = true;

            // Returns a filter that matches everything
            static FilterConfig matchAll()
            {
                return FilterConfig();
            }
        };

        /**
         * Event data structure for filtering.
         */
        struct FilterableEvent
        {
            uint32_t pid = 0;
            std::string processName;

            uint8_t protocol = 0;  // IPPROTO_TCP or IPPROTO_UDP
            uint8_t ipVersion = 0; // 4 or 6
            bool isOutbound = false;

            uint8_t localAddr[16] = {0};
            uint16_t localPort = 0;

            uint8_t remoteAddr[16] = {0};
            uint16_t remotePort = 0;

            uint32_t size = 0;
        };

        /**
         * Filter Engine.
         *
         * Evaluates events against filter configuration.
         * Thread-safe for concurrent access.
         */
        class FilterEngine
        {
        public:
            FilterEngine();
            ~FilterEngine();

            // Non-copyable
            FilterEngine(const FilterEngine &) = delete;
            FilterEngine &operator=(const FilterEngine &) = delete;

            /**
             * Sets the filter configuration.
             */
            void setFilter(const FilterConfig &config);

            /**
             * Gets the current filter configuration.
             */
            FilterConfig getFilter() const;

            /**
             * Enables or disables filtering.
             */
            void setEnabled(bool enabled);

            /**
             * Checks if filtering is enabled.
             */
            bool isEnabled() const;

            /**
             * Evaluates an event against the filter.
             *
             * @param event The event to evaluate
             * @return true if the event passes the filter, false if filtered out
             */
            bool evaluate(const FilterableEvent &event) const;

            /**
             * Resets filter to match-all state.
             */
            void reset();

            /**
             * Quick filter methods for common cases.
             */
            void filterByPid(uint32_t pid);
            void filterByProcessName(const std::string &namePattern);
            void filterByProtocol(Protocol proto);
            void filterByLocalPort(uint16_t port);
            void filterByRemotePort(uint16_t port);
            void excludePid(uint32_t pid);

        private:
            mutable CRITICAL_SECTION m_cs;
            FilterConfig m_config;
            std::regex m_processNameRegex;
            bool m_hasProcessNameRegex = false;

            bool matchesPid(const FilterableEvent &event) const;
            bool matchesProcessName(const FilterableEvent &event) const;
            bool matchesProtocol(const FilterableEvent &event) const;
            bool matchesDirection(const FilterableEvent &event) const;
            bool matchesPorts(const FilterableEvent &event) const;
            bool matchesAddresses(const FilterableEvent &event) const;
            bool matchesSize(const FilterableEvent &event) const;

            void compileProcessNameRegex();
        };

    } // namespace filter
} // namespace hindsight

#endif // HINDSIGHT_FILTER_H
