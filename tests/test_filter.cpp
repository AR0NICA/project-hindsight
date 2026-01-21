/**
 * Project Hindsight - Filter Engine Tests
 */

#include "../src/filter/filter.h"
#include <iostream>
#include <cstring>

using namespace hindsight::filter;

static int g_testsPassed = 0;
static int g_testsFailed = 0;

#define TEST(name) void name()
#define ASSERT_TRUE(cond)                                                   \
    if (!(cond))                                                            \
    {                                                                       \
        std::cerr << "  FAIL: " << #cond << " (line " << __LINE__ << ")\n"; \
        g_testsFailed++;                                                    \
        return;                                                             \
    }
#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))
#define ASSERT_EQ(a, b) ASSERT_TRUE((a) == (b))
#define PASS()       \
    g_testsPassed++; \
    std::cout << "  PASS\n";

#define RUN_TEST(name)                           \
    std::cout << "Running " << #name << "...\n"; \
    name();

// Helper: Create IPv4 address bytes
void makeIPv4(uint8_t *addr, uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    addr[0] = a;
    addr[1] = b;
    addr[2] = c;
    addr[3] = d;
}

// ============================================================================
// PortRange Tests
// ============================================================================

TEST(testPortRangeSingle)
{
    PortRange range = PortRange::single(80);
    ASSERT_TRUE(range.contains(80));
    ASSERT_FALSE(range.contains(79));
    ASSERT_FALSE(range.contains(81));
    PASS();
}

TEST(testPortRangeRange)
{
    PortRange range = PortRange::range(1000, 2000);
    ASSERT_FALSE(range.contains(999));
    ASSERT_TRUE(range.contains(1000));
    ASSERT_TRUE(range.contains(1500));
    ASSERT_TRUE(range.contains(2000));
    ASSERT_FALSE(range.contains(2001));
    PASS();
}

// ============================================================================
// IpPattern Tests
// ============================================================================

TEST(testIpPatternMatchAny)
{
    IpPattern pattern = IpPattern::any();

    uint8_t addr4[4] = {192, 168, 1, 1};
    uint8_t addr6[16] = {0};

    ASSERT_TRUE(pattern.matches(addr4, 4));
    ASSERT_TRUE(pattern.matches(addr6, 6));
    PASS();
}

TEST(testIpPatternExact)
{
    uint8_t target[4] = {192, 168, 1, 100};
    IpPattern pattern = IpPattern::exact(target, 4);

    uint8_t same[4] = {192, 168, 1, 100};
    uint8_t different[4] = {192, 168, 1, 101};

    ASSERT_TRUE(pattern.matches(same, 4));
    ASSERT_FALSE(pattern.matches(different, 4));
    PASS();
}

TEST(testIpPatternCidr24)
{
    uint8_t network[4] = {192, 168, 1, 0};
    IpPattern pattern = IpPattern::cidr(network, 4, 24);

    uint8_t inRange1[4] = {192, 168, 1, 1};
    uint8_t inRange2[4] = {192, 168, 1, 254};
    uint8_t outRange[4] = {192, 168, 2, 1};

    ASSERT_TRUE(pattern.matches(inRange1, 4));
    ASSERT_TRUE(pattern.matches(inRange2, 4));
    ASSERT_FALSE(pattern.matches(outRange, 4));
    PASS();
}

TEST(testIpPatternCidr16)
{
    uint8_t network[4] = {10, 0, 0, 0};
    IpPattern pattern = IpPattern::cidr(network, 4, 8);

    uint8_t inRange1[4] = {10, 0, 0, 1};
    uint8_t inRange2[4] = {10, 255, 255, 255};
    uint8_t outRange[4] = {11, 0, 0, 1};

    ASSERT_TRUE(pattern.matches(inRange1, 4));
    ASSERT_TRUE(pattern.matches(inRange2, 4));
    ASSERT_FALSE(pattern.matches(outRange, 4));
    PASS();
}

TEST(testIpPatternParse)
{
    IpPattern pattern;

    // Parse exact address
    ASSERT_TRUE(IpPattern::parse("192.168.1.100", pattern));
    uint8_t exact[4] = {192, 168, 1, 100};
    ASSERT_TRUE(pattern.matches(exact, 4));

    // Parse CIDR
    ASSERT_TRUE(IpPattern::parse("10.0.0.0/8", pattern));
    uint8_t inRange[4] = {10, 50, 100, 200};
    uint8_t outRange[4] = {11, 0, 0, 1};
    ASSERT_TRUE(pattern.matches(inRange, 4));
    ASSERT_FALSE(pattern.matches(outRange, 4));

    // Parse wildcard
    ASSERT_TRUE(IpPattern::parse("*", pattern));
    ASSERT_TRUE(pattern.matchAny);

    PASS();
}

// ============================================================================
// FilterConfig Tests
// ============================================================================

TEST(testFilterConfigDefaults)
{
    FilterConfig config = FilterConfig::matchAll();

    ASSERT_TRUE(config.enabled);
    ASSERT_TRUE(config.includePids.empty());
    ASSERT_TRUE(config.excludePids.empty());
    ASSERT_EQ(config.protocol, Protocol::Any);
    ASSERT_EQ(config.direction, Direction::Any);
    ASSERT_EQ(config.ipVersion, IpVersion::Any);
    ASSERT_TRUE(config.localAddress.matchAny);
    ASSERT_TRUE(config.remoteAddress.matchAny);
    ASSERT_EQ(config.minSize, 0u);
    ASSERT_EQ(config.maxSize, static_cast<uint32_t>(-1));

    PASS();
}

// ============================================================================
// FilterEngine Tests
// ============================================================================

TEST(testFilterEngineBasic)
{
    FilterEngine engine;

    FilterableEvent event;
    std::memset(&event, 0, sizeof(event));
    event.pid = 1234;
    event.processName = "test.exe";
    event.protocol = IPPROTO_TCP;
    event.isOutbound = true;
    makeIPv4(event.localAddr, 192, 168, 1, 100);
    makeIPv4(event.remoteAddr, 8, 8, 8, 8);
    event.ipVersion = 4;
    event.localPort = 12345;
    event.remotePort = 443;
    event.size = 1000;

    // Default filter should accept everything
    ASSERT_TRUE(engine.evaluate(event));

    PASS();
}

TEST(testFilterEngineDisabled)
{
    FilterEngine engine;
    engine.setEnabled(false);

    FilterableEvent event;
    std::memset(&event, 0, sizeof(event));
    event.pid = 9999;

    // Disabled filter accepts everything
    ASSERT_TRUE(engine.evaluate(event));

    // Re-enable
    engine.setEnabled(true);
    ASSERT_TRUE(engine.isEnabled());

    PASS();
}

TEST(testFilterEnginePid)
{
    FilterEngine engine;
    engine.filterByPid(1234);

    FilterableEvent event1;
    std::memset(&event1, 0, sizeof(event1));
    event1.pid = 1234;
    makeIPv4(event1.localAddr, 0, 0, 0, 0);
    makeIPv4(event1.remoteAddr, 0, 0, 0, 0);
    event1.ipVersion = 4;

    FilterableEvent event2;
    std::memset(&event2, 0, sizeof(event2));
    event2.pid = 5678;
    makeIPv4(event2.localAddr, 0, 0, 0, 0);
    makeIPv4(event2.remoteAddr, 0, 0, 0, 0);
    event2.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(event1));
    ASSERT_FALSE(engine.evaluate(event2));

    PASS();
}

TEST(testFilterEngineExcludePid)
{
    FilterEngine engine;
    engine.excludePid(9999);

    FilterableEvent event1;
    std::memset(&event1, 0, sizeof(event1));
    event1.pid = 1234;
    makeIPv4(event1.localAddr, 0, 0, 0, 0);
    makeIPv4(event1.remoteAddr, 0, 0, 0, 0);
    event1.ipVersion = 4;

    FilterableEvent event2;
    std::memset(&event2, 0, sizeof(event2));
    event2.pid = 9999;
    makeIPv4(event2.localAddr, 0, 0, 0, 0);
    makeIPv4(event2.remoteAddr, 0, 0, 0, 0);
    event2.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(event1));
    ASSERT_FALSE(engine.evaluate(event2));

    PASS();
}

TEST(testFilterEngineProtocol)
{
    FilterEngine engine;
    engine.filterByProtocol(Protocol::Tcp);

    FilterableEvent tcpEvent;
    std::memset(&tcpEvent, 0, sizeof(tcpEvent));
    tcpEvent.protocol = IPPROTO_TCP;
    makeIPv4(tcpEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(tcpEvent.remoteAddr, 0, 0, 0, 0);
    tcpEvent.ipVersion = 4;

    FilterableEvent udpEvent;
    std::memset(&udpEvent, 0, sizeof(udpEvent));
    udpEvent.protocol = IPPROTO_UDP;
    makeIPv4(udpEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(udpEvent.remoteAddr, 0, 0, 0, 0);
    udpEvent.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(tcpEvent));
    ASSERT_FALSE(engine.evaluate(udpEvent));

    PASS();
}

TEST(testFilterEnginePorts)
{
    FilterEngine engine;
    engine.filterByRemotePort(443);

    FilterableEvent httpsEvent;
    std::memset(&httpsEvent, 0, sizeof(httpsEvent));
    httpsEvent.remotePort = 443;
    makeIPv4(httpsEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(httpsEvent.remoteAddr, 0, 0, 0, 0);
    httpsEvent.ipVersion = 4;

    FilterableEvent httpEvent;
    std::memset(&httpEvent, 0, sizeof(httpEvent));
    httpEvent.remotePort = 80;
    makeIPv4(httpEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(httpEvent.remoteAddr, 0, 0, 0, 0);
    httpEvent.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(httpsEvent));
    ASSERT_FALSE(engine.evaluate(httpEvent));

    PASS();
}

TEST(testFilterEngineProcessName)
{
    FilterEngine engine;
    engine.filterByProcessName("chrome.*");

    FilterableEvent chromeEvent;
    std::memset(&chromeEvent, 0, sizeof(chromeEvent));
    chromeEvent.processName = "chrome.exe";
    makeIPv4(chromeEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(chromeEvent.remoteAddr, 0, 0, 0, 0);
    chromeEvent.ipVersion = 4;

    FilterableEvent firefoxEvent;
    std::memset(&firefoxEvent, 0, sizeof(firefoxEvent));
    firefoxEvent.processName = "firefox.exe";
    makeIPv4(firefoxEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(firefoxEvent.remoteAddr, 0, 0, 0, 0);
    firefoxEvent.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(chromeEvent));
    ASSERT_FALSE(engine.evaluate(firefoxEvent));

    PASS();
}

TEST(testFilterEngineAddressPattern)
{
    FilterEngine engine;

    FilterConfig config = FilterConfig::matchAll();
    uint8_t network[4] = {192, 168, 0, 0};
    config.remoteAddress = IpPattern::cidr(network, 4, 16);
    engine.setFilter(config);

    FilterableEvent localEvent;
    std::memset(&localEvent, 0, sizeof(localEvent));
    makeIPv4(localEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(localEvent.remoteAddr, 192, 168, 1, 100);
    localEvent.ipVersion = 4;

    FilterableEvent internetEvent;
    std::memset(&internetEvent, 0, sizeof(internetEvent));
    makeIPv4(internetEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(internetEvent.remoteAddr, 8, 8, 8, 8);
    internetEvent.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(localEvent));
    ASSERT_FALSE(engine.evaluate(internetEvent));

    PASS();
}

TEST(testFilterEngineSize)
{
    FilterEngine engine;

    FilterConfig config = FilterConfig::matchAll();
    config.minSize = 100;
    config.maxSize = 1500;
    engine.setFilter(config);

    FilterableEvent smallEvent;
    std::memset(&smallEvent, 0, sizeof(smallEvent));
    smallEvent.size = 50;
    makeIPv4(smallEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(smallEvent.remoteAddr, 0, 0, 0, 0);
    smallEvent.ipVersion = 4;

    FilterableEvent normalEvent;
    std::memset(&normalEvent, 0, sizeof(normalEvent));
    normalEvent.size = 500;
    makeIPv4(normalEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(normalEvent.remoteAddr, 0, 0, 0, 0);
    normalEvent.ipVersion = 4;

    FilterableEvent largeEvent;
    std::memset(&largeEvent, 0, sizeof(largeEvent));
    largeEvent.size = 2000;
    makeIPv4(largeEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(largeEvent.remoteAddr, 0, 0, 0, 0);
    largeEvent.ipVersion = 4;

    ASSERT_FALSE(engine.evaluate(smallEvent));
    ASSERT_TRUE(engine.evaluate(normalEvent));
    ASSERT_FALSE(engine.evaluate(largeEvent));

    PASS();
}

TEST(testFilterEngineReset)
{
    FilterEngine engine;
    engine.filterByPid(1234);
    engine.filterByProtocol(Protocol::Tcp);

    // Reset should restore default behavior
    engine.reset();

    FilterableEvent event;
    std::memset(&event, 0, sizeof(event));
    event.pid = 9999;
    event.protocol = IPPROTO_UDP;
    makeIPv4(event.localAddr, 0, 0, 0, 0);
    makeIPv4(event.remoteAddr, 0, 0, 0, 0);
    event.ipVersion = 4;

    // Should pass with reset filter
    ASSERT_TRUE(engine.evaluate(event));

    PASS();
}

TEST(testFilterEngineDirection)
{
    FilterEngine engine;

    FilterConfig config = FilterConfig::matchAll();
    config.direction = Direction::Outbound;
    engine.setFilter(config);

    FilterableEvent outEvent;
    std::memset(&outEvent, 0, sizeof(outEvent));
    outEvent.isOutbound = true;
    makeIPv4(outEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(outEvent.remoteAddr, 0, 0, 0, 0);
    outEvent.ipVersion = 4;

    FilterableEvent inEvent;
    std::memset(&inEvent, 0, sizeof(inEvent));
    inEvent.isOutbound = false;
    makeIPv4(inEvent.localAddr, 0, 0, 0, 0);
    makeIPv4(inEvent.remoteAddr, 0, 0, 0, 0);
    inEvent.ipVersion = 4;

    ASSERT_TRUE(engine.evaluate(outEvent));
    ASSERT_FALSE(engine.evaluate(inEvent));

    PASS();
}

// ============================================================================
// Main
// ============================================================================

int main()
{
    std::cout << "=== Filter Engine Tests ===\n\n";

    // PortRange tests
    RUN_TEST(testPortRangeSingle);
    RUN_TEST(testPortRangeRange);

    // IpPattern tests
    RUN_TEST(testIpPatternMatchAny);
    RUN_TEST(testIpPatternExact);
    RUN_TEST(testIpPatternCidr24);
    RUN_TEST(testIpPatternCidr16);
    RUN_TEST(testIpPatternParse);

    // FilterConfig tests
    RUN_TEST(testFilterConfigDefaults);

    // FilterEngine tests
    RUN_TEST(testFilterEngineBasic);
    RUN_TEST(testFilterEngineDisabled);
    RUN_TEST(testFilterEnginePid);
    RUN_TEST(testFilterEngineExcludePid);
    RUN_TEST(testFilterEngineProtocol);
    RUN_TEST(testFilterEnginePorts);
    RUN_TEST(testFilterEngineProcessName);
    RUN_TEST(testFilterEngineAddressPattern);
    RUN_TEST(testFilterEngineSize);
    RUN_TEST(testFilterEngineReset);
    RUN_TEST(testFilterEngineDirection);

    std::cout << "\n=== Results: " << g_testsPassed << " passed, "
              << g_testsFailed << " failed ===\n";

    return g_testsFailed > 0 ? 1 : 0;
}
