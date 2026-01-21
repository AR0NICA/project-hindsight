/**
 * Project Hindsight - Filter Engine Implementation
 */

#include "filter.h"

#include <cstring>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace hindsight
{
    namespace filter
    {

        // RAII lock wrapper
        class FilterLock
        {
        public:
            explicit FilterLock(CRITICAL_SECTION &cs) : m_cs(cs)
            {
                EnterCriticalSection(&m_cs);
            }
            ~FilterLock()
            {
                LeaveCriticalSection(&m_cs);
            }
            FilterLock(const FilterLock &) = delete;
            FilterLock &operator=(const FilterLock &) = delete;

        private:
            CRITICAL_SECTION &m_cs;
        };

        // ============================================================================
        // IpPattern Implementation
        // ============================================================================

        IpPattern IpPattern::any()
        {
            IpPattern pattern;
            pattern.matchAny = true;
            return pattern;
        }

        IpPattern IpPattern::exact(const uint8_t *addr, uint8_t version)
        {
            IpPattern pattern;
            pattern.matchAny = false;
            pattern.ipVersion = version;
            pattern.prefixLength = (version == 4) ? 32 : 128;
            size_t addrLen = (version == 4) ? 4 : 16;
            std::memcpy(pattern.address, addr, addrLen);
            return pattern;
        }

        IpPattern IpPattern::cidr(const uint8_t *addr, uint8_t version, uint8_t prefix)
        {
            IpPattern pattern;
            pattern.matchAny = false;
            pattern.ipVersion = version;
            pattern.prefixLength = prefix;
            size_t addrLen = (version == 4) ? 4 : 16;
            std::memcpy(pattern.address, addr, addrLen);
            return pattern;
        }

        bool IpPattern::parse(const std::string &str, IpPattern &outPattern)
        {
            if (str.empty() || str == "*")
            {
                outPattern = any();
                return true;
            }

            // Check for CIDR notation
            size_t slashPos = str.find('/');
            std::string addrPart = (slashPos != std::string::npos) ? str.substr(0, slashPos) : str;
            uint8_t prefix = 0;

            if (slashPos != std::string::npos)
            {
                std::string prefixPart = str.substr(slashPos + 1);
                try
                {
                    int p = std::stoi(prefixPart);
                    if (p < 0 || p > 128)
                        return false;
                    prefix = static_cast<uint8_t>(p);
                }
                catch (...)
                {
                    return false;
                }
            }

            // Try IPv4
            if (str.find(':') == std::string::npos)
            {
                uint8_t addr[4] = {0};
                int parts[4];
                int count = 0;

                std::istringstream iss(addrPart);
                std::string part;
                while (std::getline(iss, part, '.') && count < 4)
                {
                    try
                    {
                        int v = std::stoi(part);
                        if (v < 0 || v > 255)
                            return false;
                        parts[count++] = v;
                    }
                    catch (...)
                    {
                        return false;
                    }
                }

                if (count != 4)
                    return false;

                for (int i = 0; i < 4; ++i)
                {
                    addr[i] = static_cast<uint8_t>(parts[i]);
                }

                if (prefix == 0)
                    prefix = 32; // Exact match for IPv4
                if (prefix > 32)
                    return false;

                outPattern = cidr(addr, 4, prefix);
                return true;
            }

            // IPv6 parsing is complex, simplified version
            // For now, only support :: and full form
            // TODO: Complete IPv6 parsing
            return false;
        }

        bool IpPattern::matches(const uint8_t *addr, uint8_t version) const
        {
            if (matchAny)
                return true;
            if (ipVersion != 0 && ipVersion != version)
                return false;

            size_t addrLen = (version == 4) ? 4 : 16;
            uint8_t maxPrefix = (version == 4) ? 32 : 128;
            uint8_t effectivePrefix = (prefixLength == 0) ? maxPrefix : prefixLength;

            // Compare bit by bit up to prefix length
            for (size_t i = 0; i < addrLen; ++i)
            {
                uint8_t bitPos = static_cast<uint8_t>(i * 8);
                if (bitPos >= effectivePrefix)
                    break;

                uint8_t mask = 0xFF;
                if (bitPos + 8 > effectivePrefix)
                {
                    // Partial byte
                    uint8_t bitsToCompare = effectivePrefix - bitPos;
                    mask = static_cast<uint8_t>(0xFF << (8 - bitsToCompare));
                }

                if ((address[i] & mask) != (addr[i] & mask))
                {
                    return false;
                }
            }

            return true;
        }

        std::string IpPattern::toString() const
        {
            if (matchAny)
                return "*";

            std::ostringstream oss;

            if (ipVersion == 4)
            {
                oss << static_cast<int>(address[0]) << "."
                    << static_cast<int>(address[1]) << "."
                    << static_cast<int>(address[2]) << "."
                    << static_cast<int>(address[3]);
                if (prefixLength != 32)
                {
                    oss << "/" << static_cast<int>(prefixLength);
                }
            }
            else if (ipVersion == 6)
            {
                // Simplified IPv6 output
                for (int i = 0; i < 16; i += 2)
                {
                    if (i > 0)
                        oss << ":";
                    uint16_t word = (static_cast<uint16_t>(address[i]) << 8) | address[i + 1];
                    oss << std::hex << word;
                }
                oss << std::dec;
                if (prefixLength != 128)
                {
                    oss << "/" << static_cast<int>(prefixLength);
                }
            }

            return oss.str();
        }

        // ============================================================================
        // FilterEngine Implementation
        // ============================================================================

        FilterEngine::FilterEngine()
        {
            InitializeCriticalSection(&m_cs);
        }

        FilterEngine::~FilterEngine()
        {
            DeleteCriticalSection(&m_cs);
        }

        void FilterEngine::setFilter(const FilterConfig &config)
        {
            FilterLock lock(m_cs);
            m_config = config;
            compileProcessNameRegex();
        }

        FilterConfig FilterEngine::getFilter() const
        {
            FilterLock lock(m_cs);
            return m_config;
        }

        void FilterEngine::setEnabled(bool enabled)
        {
            FilterLock lock(m_cs);
            m_config.enabled = enabled;
        }

        bool FilterEngine::isEnabled() const
        {
            FilterLock lock(m_cs);
            return m_config.enabled;
        }

        bool FilterEngine::evaluate(const FilterableEvent &event) const
        {
            FilterLock lock(m_cs);

            if (!m_config.enabled)
            {
                return true; // Filter disabled, pass everything
            }

            // All conditions must match
            return matchesPid(event) &&
                   matchesProcessName(event) &&
                   matchesProtocol(event) &&
                   matchesDirection(event) &&
                   matchesPorts(event) &&
                   matchesAddresses(event) &&
                   matchesSize(event);
        }

        void FilterEngine::reset()
        {
            FilterLock lock(m_cs);
            m_config = FilterConfig::matchAll();
            m_hasProcessNameRegex = false;
        }

        void FilterEngine::filterByPid(uint32_t pid)
        {
            FilterLock lock(m_cs);
            m_config.includePids.clear();
            m_config.includePids.push_back(pid);
        }

        void FilterEngine::filterByProcessName(const std::string &namePattern)
        {
            FilterLock lock(m_cs);
            m_config.processNamePattern = namePattern;
            compileProcessNameRegex();
        }

        void FilterEngine::filterByProtocol(Protocol proto)
        {
            FilterLock lock(m_cs);
            m_config.protocol = proto;
        }

        void FilterEngine::filterByLocalPort(uint16_t port)
        {
            FilterLock lock(m_cs);
            m_config.localPorts.clear();
            m_config.localPorts.push_back(PortRange::single(port));
        }

        void FilterEngine::filterByRemotePort(uint16_t port)
        {
            FilterLock lock(m_cs);
            m_config.remotePorts.clear();
            m_config.remotePorts.push_back(PortRange::single(port));
        }

        void FilterEngine::excludePid(uint32_t pid)
        {
            FilterLock lock(m_cs);
            auto it = std::find(m_config.excludePids.begin(), m_config.excludePids.end(), pid);
            if (it == m_config.excludePids.end())
            {
                m_config.excludePids.push_back(pid);
            }
        }

        bool FilterEngine::matchesPid(const FilterableEvent &event) const
        {
            // Check exclusions first
            for (uint32_t excludedPid : m_config.excludePids)
            {
                if (event.pid == excludedPid)
                {
                    return false;
                }
            }

            // If no inclusions specified, accept all
            if (m_config.includePids.empty())
            {
                return true;
            }

            // Check inclusions
            for (uint32_t includedPid : m_config.includePids)
            {
                if (event.pid == includedPid)
                {
                    return true;
                }
            }

            return false;
        }

        bool FilterEngine::matchesProcessName(const FilterableEvent &event) const
        {
            if (!m_hasProcessNameRegex)
            {
                return true; // No pattern, match all
            }

            try
            {
                return std::regex_search(event.processName, m_processNameRegex);
            }
            catch (...)
            {
                return true; // On regex error, pass through
            }
        }

        bool FilterEngine::matchesProtocol(const FilterableEvent &event) const
        {
            if (m_config.protocol == Protocol::Any)
            {
                return true;
            }

            if (m_config.protocol == Protocol::Tcp && event.protocol == IPPROTO_TCP)
            {
                return true;
            }

            if (m_config.protocol == Protocol::Udp && event.protocol == IPPROTO_UDP)
            {
                return true;
            }

            return false;
        }

        bool FilterEngine::matchesDirection(const FilterableEvent &event) const
        {
            if (m_config.direction == Direction::Any)
            {
                return true;
            }

            if (m_config.direction == Direction::Outbound && event.isOutbound)
            {
                return true;
            }

            if (m_config.direction == Direction::Inbound && !event.isOutbound)
            {
                return true;
            }

            return false;
        }

        bool FilterEngine::matchesPorts(const FilterableEvent &event) const
        {
            // Check local port
            if (!m_config.localPorts.empty())
            {
                bool matches = false;
                for (const auto &range : m_config.localPorts)
                {
                    if (range.contains(event.localPort))
                    {
                        matches = true;
                        break;
                    }
                }
                if (!matches)
                    return false;
            }

            // Check remote port
            if (!m_config.remotePorts.empty())
            {
                bool matches = false;
                for (const auto &range : m_config.remotePorts)
                {
                    if (range.contains(event.remotePort))
                    {
                        matches = true;
                        break;
                    }
                }
                if (!matches)
                    return false;
            }

            return true;
        }

        bool FilterEngine::matchesAddresses(const FilterableEvent &event) const
        {
            // Check IP version filter
            if (m_config.ipVersion != IpVersion::Any)
            {
                if (static_cast<uint8_t>(m_config.ipVersion) != event.ipVersion)
                {
                    return false;
                }
            }

            // Check local address
            if (!m_config.localAddress.matches(event.localAddr, event.ipVersion))
            {
                return false;
            }

            // Check remote address
            if (!m_config.remoteAddress.matches(event.remoteAddr, event.ipVersion))
            {
                return false;
            }

            return true;
        }

        bool FilterEngine::matchesSize(const FilterableEvent &event) const
        {
            return event.size >= m_config.minSize && event.size <= m_config.maxSize;
        }

        void FilterEngine::compileProcessNameRegex()
        {
            // Note: Called with lock held

            if (m_config.processNamePattern.empty())
            {
                m_hasProcessNameRegex = false;
                return;
            }

            try
            {
                m_processNameRegex = std::regex(
                    m_config.processNamePattern,
                    std::regex::icase | std::regex::optimize);
                m_hasProcessNameRegex = true;
            }
            catch (...)
            {
                m_hasProcessNameRegex = false;
            }
        }

    } // namespace filter
} // namespace hindsight
