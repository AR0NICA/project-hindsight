/**
 * Project Hindsight - Log Export Tests
 */

#include "../src/log/log_export.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstring>
#include <cstdio>

using namespace hindsight::log;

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

// Test directory for output files
static const char *TEST_DIR = "build/test_output";

// Helper to create test directory
void ensureTestDir()
{
    CreateDirectoryA(TEST_DIR, nullptr);
}

// Helper to read file contents
std::string readFile(const std::string &path)
{
    std::ifstream file(path);
    if (!file.is_open())
        return "";

    std::ostringstream oss;
    oss << file.rdbuf();
    return oss.str();
}

// Helper to create a sample log record
LogRecord createSampleRecord(uint32_t pid = 1234)
{
    LogRecord record;
    record.timestamp = 1705333200000ULL; // 2024-01-15 15:00:00.000
    record.pid = pid;
    record.processName = "test.exe";
    record.protocol = 6; // TCP
    record.isOutbound = true;
    record.ipVersion = 4;
    record.localAddr = "192.168.1.100";
    record.localPort = 12345;
    record.remoteAddr = "8.8.8.8";
    record.remotePort = 443;
    record.size = 1500;
    return record;
}

// ============================================================================
// LogRecord Tests
// ============================================================================

TEST(testLogRecordProtocolName)
{
    LogRecord record;

    record.protocol = 6; // TCP
    ASSERT_EQ(record.protocolName(), "TCP");

    record.protocol = 17; // UDP
    ASSERT_EQ(record.protocolName(), "UDP");

    record.protocol = 99; // Unknown
    ASSERT_EQ(record.protocolName(), "UNKNOWN");

    PASS();
}

TEST(testLogRecordDirection)
{
    LogRecord record;

    record.isOutbound = true;
    ASSERT_EQ(record.directionString(), "OUT");

    record.isOutbound = false;
    ASSERT_EQ(record.directionString(), "IN");

    PASS();
}

TEST(testLogRecordTimestamp)
{
    LogRecord record;
    record.timestamp = 1705333200000ULL; // Known timestamp

    std::string ts = record.timestampString();
    // Should contain date parts
    ASSERT_TRUE(ts.find("2024") != std::string::npos);
    ASSERT_TRUE(ts.find("-01-") != std::string::npos);

    PASS();
}

// ============================================================================
// CSV Export Tests
// ============================================================================

TEST(testCsvExportBasic)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_basic.csv";

    {
        LogExporter exporter(path, ExportFormat::Csv);
        ASSERT_TRUE(exporter.isOpen());
        ASSERT_EQ(exporter.getFormat(), ExportFormat::Csv);

        exporter.writeHeader();
        exporter.writeRecord(createSampleRecord());
    }

    std::string content = readFile(path);
    ASSERT_TRUE(content.find("timestamp,pid,process_name") != std::string::npos);
    ASSERT_TRUE(content.find("1234") != std::string::npos);
    ASSERT_TRUE(content.find("test.exe") != std::string::npos);
    ASSERT_TRUE(content.find("TCP") != std::string::npos);

    PASS();
}

TEST(testCsvExportMultiple)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_multiple.csv";

    {
        LogExporter exporter(path, ExportFormat::Csv);
        exporter.writeHeader();

        std::vector<LogRecord> records;
        for (int i = 0; i < 5; ++i)
        {
            records.push_back(createSampleRecord(1000 + i));
        }

        size_t written = exporter.writeRecords(records);
        ASSERT_EQ(written, 5u);
        ASSERT_EQ(exporter.getRecordCount(), 5u);
    }

    std::string content = readFile(path);
    ASSERT_TRUE(content.find("1000") != std::string::npos);
    ASSERT_TRUE(content.find("1004") != std::string::npos);

    PASS();
}

TEST(testCsvEscaping)
{
    // Test CSV escaping
    ASSERT_EQ(LogExporter::escapeCsv("simple"), "simple");
    ASSERT_EQ(LogExporter::escapeCsv("with,comma"), "\"with,comma\"");
    ASSERT_EQ(LogExporter::escapeCsv("with\"quote"), "\"with\"\"quote\"");
    ASSERT_EQ(LogExporter::escapeCsv("with\nnewline"), "\"with\nnewline\"");

    PASS();
}

// ============================================================================
// JSON Export Tests
// ============================================================================

TEST(testJsonExportBasic)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_basic.json";

    {
        LogExporter exporter(path, ExportFormat::Json);
        ASSERT_TRUE(exporter.isOpen());
        ASSERT_EQ(exporter.getFormat(), ExportFormat::Json);

        exporter.writeHeader();
        exporter.writeRecord(createSampleRecord());
    }

    std::string content = readFile(path);
    ASSERT_TRUE(content.find("[") != std::string::npos);
    ASSERT_TRUE(content.find("]") != std::string::npos);
    ASSERT_TRUE(content.find("\"pid\": 1234") != std::string::npos);
    ASSERT_TRUE(content.find("\"process_name\": \"test.exe\"") != std::string::npos);

    PASS();
}

TEST(testJsonExportMultiple)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_multiple.json";

    {
        LogExporter exporter(path, ExportFormat::Json);
        exporter.writeHeader();

        for (int i = 0; i < 3; ++i)
        {
            exporter.writeRecord(createSampleRecord(2000 + i));
        }
    }

    std::string content = readFile(path);
    // Check that records are comma-separated
    ASSERT_TRUE(content.find("},") != std::string::npos);
    ASSERT_TRUE(content.find("\"pid\": 2000") != std::string::npos);
    ASSERT_TRUE(content.find("\"pid\": 2002") != std::string::npos);

    PASS();
}

TEST(testJsonEscaping)
{
    ASSERT_EQ(LogExporter::escapeJson("simple"), "simple");
    ASSERT_EQ(LogExporter::escapeJson("with\"quote"), "with\\\"quote");
    ASSERT_EQ(LogExporter::escapeJson("with\\backslash"), "with\\\\backslash");
    ASSERT_EQ(LogExporter::escapeJson("with\nnewline"), "with\\nnewline");
    ASSERT_EQ(LogExporter::escapeJson("with\ttab"), "with\\ttab");

    PASS();
}

// ============================================================================
// Filename Generation Tests
// ============================================================================

TEST(testGenerateFilename)
{
    std::string csvName = LogExporter::generateFilename("traffic", ExportFormat::Csv);
    ASSERT_TRUE(csvName.find("traffic_") != std::string::npos);
    ASSERT_TRUE(csvName.find(".csv") != std::string::npos);

    std::string jsonName = LogExporter::generateFilename("traffic", ExportFormat::Json);
    ASSERT_TRUE(jsonName.find(".json") != std::string::npos);

    PASS();
}

// ============================================================================
// Stats Export Tests
// ============================================================================

TEST(testStatsExportCsv)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_stats.csv";

    {
        LogExporter exporter(path, ExportFormat::Csv);

        StatsRecord stats;
        stats.startTime = 1705333200000ULL;
        stats.endTime = 1705336800000ULL;
        stats.pid = 1234;
        stats.processName = "chrome.exe";
        stats.bytesSent = 1024 * 1024;
        stats.bytesReceived = 10 * 1024 * 1024;
        stats.packetsSent = 1000;
        stats.packetsReceived = 5000;
        stats.connections = 50;

        ASSERT_TRUE(exporter.writeStats(stats));
    }

    std::string content = readFile(path);
    ASSERT_TRUE(content.find("1234") != std::string::npos);
    ASSERT_TRUE(content.find("chrome.exe") != std::string::npos);
    ASSERT_TRUE(content.find("1048576") != std::string::npos); // 1024*1024

    PASS();
}

TEST(testStatsExportJson)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_stats.json";

    {
        LogExporter exporter(path, ExportFormat::Json);
        exporter.writeHeader();

        StatsRecord stats;
        stats.startTime = 1705333200000ULL;
        stats.endTime = 1705336800000ULL;
        stats.pid = 5678;
        stats.processName = "firefox.exe";
        stats.bytesSent = 2048;
        stats.bytesReceived = 4096;
        stats.packetsSent = 10;
        stats.packetsReceived = 20;
        stats.connections = 5;

        ASSERT_TRUE(exporter.writeStats(stats));
    }

    std::string content = readFile(path);
    ASSERT_TRUE(content.find("\"pid\": 5678") != std::string::npos);
    ASSERT_TRUE(content.find("\"bytes_sent\": 2048") != std::string::npos);

    PASS();
}

// ============================================================================
// Rotating Exporter Tests
// ============================================================================

TEST(testRotatingExporterBasic)
{
    ensureTestDir();

    RotatingLogExporter exporter(TEST_DIR, "rotating_test", ExportFormat::Csv, 0, 0);
    ASSERT_TRUE(exporter.isReady());

    for (int i = 0; i < 10; ++i)
    {
        ASSERT_TRUE(exporter.writeRecord(createSampleRecord(3000 + i)));
    }

    ASSERT_EQ(exporter.getTotalRecordCount(), 10u);
    ASSERT_EQ(exporter.getFileCount(), 1u);

    PASS();
}

TEST(testRotatingExporterManualRotate)
{
    ensureTestDir();

    RotatingLogExporter exporter(TEST_DIR, "rotate_manual", ExportFormat::Json, 0, 0);
    ASSERT_TRUE(exporter.isReady());

    exporter.writeRecord(createSampleRecord(4000));
    ASSERT_EQ(exporter.getFileCount(), 1u);

    exporter.rotate();
    ASSERT_EQ(exporter.getFileCount(), 2u);

    exporter.writeRecord(createSampleRecord(4001));
    ASSERT_EQ(exporter.getTotalRecordCount(), 2u);

    PASS();
}

// ============================================================================
// File Operations Tests
// ============================================================================

TEST(testFlushAndClose)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_flush.csv";

    LogExporter exporter(path, ExportFormat::Csv);
    exporter.writeHeader();
    exporter.writeRecord(createSampleRecord());
    exporter.flush();

    ASSERT_TRUE(exporter.getFileSize() > 0);

    exporter.close();
    ASSERT_FALSE(exporter.isOpen());

    PASS();
}

TEST(testGetFileSize)
{
    ensureTestDir();
    std::string path = std::string(TEST_DIR) + "/test_size.csv";

    LogExporter exporter(path, ExportFormat::Csv);
    ASSERT_EQ(exporter.getFileSize(), 0u);

    exporter.writeHeader();
    uint64_t sizeAfterHeader = exporter.getFileSize();
    ASSERT_TRUE(sizeAfterHeader > 0);

    exporter.writeRecord(createSampleRecord());
    uint64_t sizeAfterRecord = exporter.getFileSize();
    ASSERT_TRUE(sizeAfterRecord > sizeAfterHeader);

    PASS();
}

// ============================================================================
// Main
// ============================================================================

int main()
{
    std::cout << "=== Log Export Tests ===\n\n";

    // LogRecord tests
    RUN_TEST(testLogRecordProtocolName);
    RUN_TEST(testLogRecordDirection);
    RUN_TEST(testLogRecordTimestamp);

    // CSV export tests
    RUN_TEST(testCsvExportBasic);
    RUN_TEST(testCsvExportMultiple);
    RUN_TEST(testCsvEscaping);

    // JSON export tests
    RUN_TEST(testJsonExportBasic);
    RUN_TEST(testJsonExportMultiple);
    RUN_TEST(testJsonEscaping);

    // Filename generation tests
    RUN_TEST(testGenerateFilename);

    // Stats export tests
    RUN_TEST(testStatsExportCsv);
    RUN_TEST(testStatsExportJson);

    // Rotating exporter tests
    RUN_TEST(testRotatingExporterBasic);
    RUN_TEST(testRotatingExporterManualRotate);

    // File operations tests
    RUN_TEST(testFlushAndClose);
    RUN_TEST(testGetFileSize);

    std::cout << "\n=== Results: " << g_testsPassed << " passed, "
              << g_testsFailed << " failed ===\n";

    return g_testsFailed > 0 ? 1 : 0;
}
