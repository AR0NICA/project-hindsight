/**
 * Project Hindsight - ETW Event Structure Implementations
 */

#include "events.h"

#include <cstring>
#include <sstream>
#include <iomanip>
#include <cstdio>

namespace hindsight
{
    namespace etw
    {

        std::string IpAddress::toString() const
        {
            char buffer[64] = {0};

            if (version == IpVersion::IPv4)
            {
                // Convert IPv4 to string manually
                // addr.v4 is in network byte order
                uint8_t *bytes = (uint8_t *)&addr.v4;
                std::snprintf(buffer, sizeof(buffer), "%u.%u.%u.%u",
                              bytes[0], bytes[1], bytes[2], bytes[3]);
            }
            else
            {
                // Convert IPv6 to string
                // Find longest run of zeros for :: compression
                std::snprintf(buffer, sizeof(buffer),
                              "%x:%x:%x:%x:%x:%x:%x:%x",
                              (addr.v6[0] << 8) | addr.v6[1],
                              (addr.v6[2] << 8) | addr.v6[3],
                              (addr.v6[4] << 8) | addr.v6[5],
                              (addr.v6[6] << 8) | addr.v6[7],
                              (addr.v6[8] << 8) | addr.v6[9],
                              (addr.v6[10] << 8) | addr.v6[11],
                              (addr.v6[12] << 8) | addr.v6[13],
                              (addr.v6[14] << 8) | addr.v6[15]);

                // Simple compression: replace leading zeros with ::
                std::string result(buffer);

                // Handle special cases
                if (result == "0:0:0:0:0:0:0:0")
                {
                    return "::";
                }
                if (result == "0:0:0:0:0:0:0:1")
                {
                    return "::1";
                }

                // Compress leading zeros (simple case)
                size_t pos = result.find("0:0:0:0:0:0:0:");
                if (pos == 0)
                {
                    return "::" + result.substr(14);
                }
                pos = result.find("0:0:0:0:0:0:");
                if (pos == 0)
                {
                    return "::" + result.substr(12);
                }
                pos = result.find("0:0:0:0:0:");
                if (pos == 0)
                {
                    return "::" + result.substr(10);
                }
                pos = result.find("0:0:0:0:");
                if (pos == 0)
                {
                    return "::" + result.substr(8);
                }
                pos = result.find("0:0:0:");
                if (pos == 0)
                {
                    return "::" + result.substr(6);
                }
                pos = result.find("0:0:");
                if (pos == 0)
                {
                    return "::" + result.substr(4);
                }

                return result;
            }

            return std::string(buffer);
        }

        IpAddress IpAddress::fromIPv4(uint32_t address)
        {
            IpAddress ip;
            ip.version = IpVersion::IPv4;
            ip.addr.v4 = address;
            return ip;
        }

        IpAddress IpAddress::fromIPv6(const uint8_t *address)
        {
            IpAddress ip;
            ip.version = IpVersion::IPv6;
            std::memcpy(ip.addr.v6, address, 16);
            return ip;
        }

        bool IpAddress::operator==(const IpAddress &other) const
        {
            if (version != other.version)
            {
                return false;
            }

            if (version == IpVersion::IPv4)
            {
                return addr.v4 == other.addr.v4;
            }
            else
            {
                return std::memcmp(addr.v6, other.addr.v6, 16) == 0;
            }
        }

    } // namespace etw
} // namespace hindsight
