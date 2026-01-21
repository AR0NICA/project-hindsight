/**
 * Project Hindsight - Graph Renderer Tests
 */

#include "../src/graph/graph.h"
#include <iostream>
#include <cstring>

using namespace hindsight::graph;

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

// ============================================================================
// Format Tests
// ============================================================================

TEST(testFormatRateBytes)
{
    ASSERT_EQ(GraphRenderer::formatRate(0), "0 B/s");
    ASSERT_EQ(GraphRenderer::formatRate(512), "512 B/s");
    ASSERT_EQ(GraphRenderer::formatRate(1000), "1000 B/s");
    PASS();
}

TEST(testFormatRateKilobytes)
{
    ASSERT_EQ(GraphRenderer::formatRate(1024), "1.0 KB/s");
    ASSERT_EQ(GraphRenderer::formatRate(1536), "1.5 KB/s");
    ASSERT_EQ(GraphRenderer::formatRate(10240), "10.0 KB/s");
    PASS();
}

TEST(testFormatRateMegabytes)
{
    ASSERT_EQ(GraphRenderer::formatRate(1024 * 1024), "1.0 MB/s");
    ASSERT_EQ(GraphRenderer::formatRate(1024 * 1024 + 512 * 1024), "1.5 MB/s");
    ASSERT_EQ(GraphRenderer::formatRate(100 * 1024 * 1024), "100.0 MB/s");
    PASS();
}

TEST(testFormatRateGigabytes)
{
    ASSERT_EQ(GraphRenderer::formatRate(1024ULL * 1024 * 1024), "1.0 GB/s");
    ASSERT_EQ(GraphRenderer::formatRate(10ULL * 1024 * 1024 * 1024), "10.0 GB/s");
    PASS();
}

TEST(testFormatBytes)
{
    ASSERT_EQ(GraphRenderer::formatBytes(0), "0 B");
    ASSERT_EQ(GraphRenderer::formatBytes(512), "512 B");
    ASSERT_EQ(GraphRenderer::formatBytes(1024), "1.0 KB");
    ASSERT_EQ(GraphRenderer::formatBytes(1024 * 1024), "1.0 MB");
    ASSERT_EQ(GraphRenderer::formatBytes(1024ULL * 1024 * 1024), "1.0 GB");
    ASSERT_EQ(GraphRenderer::formatBytes(1024ULL * 1024 * 1024 * 1024), "1.0 TB");
    PASS();
}

// ============================================================================
// Constructor Tests
// ============================================================================

TEST(testRendererConstruction)
{
    GraphRenderer renderer(80, 20);

    ASSERT_EQ(renderer.getWidth(), 80);
    ASSERT_EQ(renderer.getHeight(), 20);
    ASSERT_EQ(renderer.getStyle(), GraphStyle::Bars);
    ASSERT_TRUE(renderer.getUseUnicode());

    PASS();
}

TEST(testRendererSetDimensions)
{
    GraphRenderer renderer;
    renderer.setDimensions(100, 30);

    ASSERT_EQ(renderer.getWidth(), 100);
    ASSERT_EQ(renderer.getHeight(), 30);

    PASS();
}

TEST(testRendererSetStyle)
{
    GraphRenderer renderer;
    renderer.setStyle(GraphStyle::Line);

    ASSERT_EQ(renderer.getStyle(), GraphStyle::Line);

    PASS();
}

// ============================================================================
// Sparkline Tests
// ============================================================================

TEST(testSparklineEmpty)
{
    GraphRenderer renderer(10, 1);
    std::string result = renderer.renderSparkline({});

    ASSERT_EQ(result.length(), 10u); // Should be padded to width

    PASS();
}

TEST(testSparklineZeros)
{
    GraphRenderer renderer(5, 1);
    std::vector<uint64_t> data = {0, 0, 0, 0, 0};
    std::string result = renderer.renderSparkline(data);

    // With all zeros, each character should be a block (since 0/1 = 0, gets lowest block)
    ASSERT_TRUE(result.length() > 0);

    PASS();
}

TEST(testSparklineIncreasing)
{
    GraphRenderer renderer(5, 1);
    renderer.setUseUnicode(false); // Use ASCII for predictable output

    std::vector<uint64_t> data = {0, 25, 50, 75, 100};
    std::string result = renderer.renderSparkline(data);

    // Should show increasing values
    ASSERT_EQ(result.length(), 5u);

    PASS();
}

// ============================================================================
// Bar Graph Tests
// ============================================================================

TEST(testBarsEmpty)
{
    GraphRenderer renderer(10, 5);
    RenderedGraph result = renderer.renderBars({});

    ASSERT_EQ(result.lines.size(), 5u);

    PASS();
}

TEST(testBarsBasic)
{
    GraphRenderer renderer(10, 5);
    std::vector<uint64_t> data = {100, 200, 300, 400, 500};

    RenderedGraph result = renderer.renderBars(data);

    ASSERT_EQ(result.lines.size(), 5u);
    ASSERT_EQ(result.maxValue, 500u);
    ASSERT_TRUE(result.scaleMax >= 500u);
    ASSERT_FALSE(result.scaleLabel.empty());

    PASS();
}

TEST(testBarsWithPadding)
{
    GraphRenderer renderer(20, 5); // Width 20, but only 5 data points
    std::vector<uint64_t> data = {100, 200, 300, 400, 500};

    RenderedGraph result = renderer.renderBars(data);

    ASSERT_EQ(result.lines.size(), 5u);
    // Lines should still be generated

    PASS();
}

TEST(testBarsMoreDataThanWidth)
{
    GraphRenderer renderer(5, 3); // Width 5, but 10 data points
    std::vector<uint64_t> data = {100, 200, 300, 400, 500, 600, 700, 800, 900, 1000};

    RenderedGraph result = renderer.renderBars(data);

    ASSERT_EQ(result.lines.size(), 3u);
    // Should only show last 5 data points

    PASS();
}

// ============================================================================
// Dual Bars Tests
// ============================================================================

TEST(testDualBarsBasic)
{
    GraphRenderer renderer(10, 10); // Even height for splitting
    std::vector<uint64_t> data1 = {100, 200, 300};
    std::vector<uint64_t> data2 = {150, 250, 350};

    RenderedGraph result = renderer.renderDualBars(data1, data2);

    ASSERT_EQ(result.lines.size(), 10u);
    ASSERT_EQ(result.maxValue, 350u); // Max of both series

    PASS();
}

TEST(testDualBarsUnequal)
{
    GraphRenderer renderer(10, 10);
    std::vector<uint64_t> data1 = {100, 200, 300, 400, 500};
    std::vector<uint64_t> data2 = {150, 250};

    RenderedGraph result = renderer.renderDualBars(data1, data2);

    ASSERT_EQ(result.lines.size(), 10u);
    ASSERT_EQ(result.maxValue, 500u);

    PASS();
}

// ============================================================================
// Color Tests
// ============================================================================

TEST(testColorCodes)
{
    ASSERT_EQ(GraphRenderer::getColorCode(GraphColor::Green), "\x1b[32m");
    ASSERT_EQ(GraphRenderer::getColorCode(GraphColor::Blue), "\x1b[34m");
    ASSERT_EQ(GraphRenderer::getColorCode(GraphColor::Cyan), "\x1b[36m");
    ASSERT_EQ(GraphRenderer::getColorCode(GraphColor::Yellow), "\x1b[33m");
    ASSERT_EQ(GraphRenderer::getColorCode(GraphColor::Red), "\x1b[31m");
    ASSERT_EQ(GraphRenderer::getColorCode(GraphColor::White), "\x1b[37m");
    ASSERT_EQ(GraphRenderer::getResetCode(), "\x1b[0m");

    PASS();
}

// ============================================================================
// Axis Config Tests
// ============================================================================

TEST(testAxisConfigDefault)
{
    GraphRenderer renderer;
    AxisConfig config = renderer.getAxisConfig();

    ASSERT_TRUE(config.showLabels);
    ASSERT_FALSE(config.showGrid);
    ASSERT_TRUE(config.autoScale);
    ASSERT_EQ(config.minValue, 0u);
    ASSERT_EQ(config.maxValue, 0u);

    PASS();
}

TEST(testAxisConfigCustom)
{
    GraphRenderer renderer;

    AxisConfig config;
    config.autoScale = false;
    config.maxValue = 1000000; // 1 MB/s fixed scale
    renderer.setAxisConfig(config);

    std::vector<uint64_t> data = {100, 200, 300};
    RenderedGraph result = renderer.renderBars(data);

    // With fixed scale, scaleMax should be our custom value
    ASSERT_EQ(result.scaleMax, 1000000u);

    PASS();
}

// ============================================================================
// Unicode vs ASCII Tests
// ============================================================================

TEST(testUnicodeFallback)
{
    GraphRenderer renderer(5, 3);
    renderer.setUseUnicode(false);

    std::vector<uint64_t> data = {100, 200, 300, 400, 500};
    RenderedGraph result = renderer.renderBars(data);

    // Should complete without error using ASCII characters
    ASSERT_EQ(result.lines.size(), 3u);

    PASS();
}

// ============================================================================
// Visual Demo (not a test, just for visual verification)
// ============================================================================

void visualDemo()
{
    std::cout << "\n=== Visual Demo ===\n\n";

    GraphRenderer renderer(40, 8);

    // Generate sample data (simulated bandwidth over time)
    std::vector<uint64_t> download = {
        10240, 15360, 20480, 25600, 30720,
        51200, 102400, 153600, 204800, 256000,
        128000, 64000, 32000, 48000, 64000,
        80000, 96000, 112000, 128000, 144000,
        160000, 180000, 200000, 220000, 240000,
        200000, 160000, 120000, 80000, 40000,
        60000, 80000, 100000, 120000, 140000,
        160000, 180000, 200000, 220000, 240000};

    std::cout << "Download bandwidth over time (green):\n";
    RenderedGraph result = renderer.renderBars(download, GraphColor::Green);

    std::cout << "Scale: " << result.scaleLabel << "\n";
    for (const auto &line : result.lines)
    {
        std::cout << line << "\n";
    }

    std::cout << "\nSparkline: ";
    std::cout << GraphRenderer::getColorCode(GraphColor::Cyan);
    std::cout << renderer.renderSparkline(download);
    std::cout << GraphRenderer::getResetCode() << "\n";

    std::cout << "\n";
}

// ============================================================================
// Main
// ============================================================================

int main()
{
    std::cout << "=== Graph Renderer Tests ===\n\n";

    // Format tests
    RUN_TEST(testFormatRateBytes);
    RUN_TEST(testFormatRateKilobytes);
    RUN_TEST(testFormatRateMegabytes);
    RUN_TEST(testFormatRateGigabytes);
    RUN_TEST(testFormatBytes);

    // Constructor tests
    RUN_TEST(testRendererConstruction);
    RUN_TEST(testRendererSetDimensions);
    RUN_TEST(testRendererSetStyle);

    // Sparkline tests
    RUN_TEST(testSparklineEmpty);
    RUN_TEST(testSparklineZeros);
    RUN_TEST(testSparklineIncreasing);

    // Bar graph tests
    RUN_TEST(testBarsEmpty);
    RUN_TEST(testBarsBasic);
    RUN_TEST(testBarsWithPadding);
    RUN_TEST(testBarsMoreDataThanWidth);

    // Dual bars tests
    RUN_TEST(testDualBarsBasic);
    RUN_TEST(testDualBarsUnequal);

    // Color tests
    RUN_TEST(testColorCodes);

    // Axis config tests
    RUN_TEST(testAxisConfigDefault);
    RUN_TEST(testAxisConfigCustom);

    // Unicode tests
    RUN_TEST(testUnicodeFallback);

    std::cout << "\n=== Results: " << g_testsPassed << " passed, "
              << g_testsFailed << " failed ===\n";

    // Run visual demo
    visualDemo();

    return g_testsFailed > 0 ? 1 : 0;
}
