/**
 * Project Hindsight - Log Export Module
 * CSV and JSON export for network traffic logs
 */

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>
#include <fstream>

namespace hindsight
{
    namespace log
    {

        /**
         * Export format
         */
        enum class ExportFormat
        {
            Csv,
            Json
        };

        /**
         * Log record representing a single network event
         */
        struct LogRecord
        {
            uint64_t timestamp;      // Unix timestamp in milliseconds
            uint32_t pid;            // Process ID
            std::string processName; // Process name
            uint8_t protocol;        // IPPROTO_TCP or IPPROTO_UDP
            bool isOutbound;         // Direction
            uint8_t ipVersion;       // 4 or 6
            std::string localAddr;   // Local IP address (string form)
            uint16_t localPort;      // Local port
            std::string remoteAddr;  // Remote IP address (string form)
            uint16_t remotePort;     // Remote port
            uint32_t size;           // Packet/transfer size in bytes

            /**
             * Get protocol name
             */
            std::string protocolName() const;

            /**
             * Get direction string
             */
            std::string directionString() const;

            /**
             * Format timestamp as ISO 8601
             */
            std::string timestampString() const;
        };

        /**
         * Aggregate statistics record
         */
        struct StatsRecord
        {
            uint64_t startTime;       // Period start (Unix ms)
            uint64_t endTime;         // Period end (Unix ms)
            uint32_t pid;             // Process ID (0 for total)
            std::string processName;  // Process name (empty for total)
            uint64_t bytesSent;       // Total bytes sent
            uint64_t bytesReceived;   // Total bytes received
            uint64_t packetsSent;     // Total packets sent
            uint64_t packetsReceived; // Total packets received
            uint32_t connections;     // Number of connections
        };

        /**
         * Log exporter for CSV and JSON formats
         */
        class LogExporter
        {
        public:
            /**
             * Construct exporter with output file path
             * @param filePath Output file path
             * @param format Export format (CSV or JSON)
             */
            LogExporter(const std::string &filePath, ExportFormat format);

            /**
             * Destructor - closes file
             */
            ~LogExporter();

            /**
             * Check if exporter is ready
             */
            bool isOpen() const { return m_file.is_open(); }

            /**
             * Get the file path
             */
            std::string getFilePath() const { return m_filePath; }

            /**
             * Get the export format
             */
            ExportFormat getFormat() const { return m_format; }

            /**
             * Write header (call once at start)
             * @return true on success
             */
            bool writeHeader();

            /**
             * Write a single log record
             * @param record Log record to write
             * @return true on success
             */
            bool writeRecord(const LogRecord &record);

            /**
             * Write multiple log records
             * @param records Vector of log records
             * @return Number of records written
             */
            size_t writeRecords(const std::vector<LogRecord> &records);

            /**
             * Write statistics record
             * @param stats Statistics record
             * @return true on success
             */
            bool writeStats(const StatsRecord &stats);

            /**
             * Write footer (call once at end)
             * @return true on success
             */
            bool writeFooter();

            /**
             * Flush buffered data to file
             */
            void flush();

            /**
             * Close the file
             */
            void close();

            /**
             * Get number of records written
             */
            size_t getRecordCount() const { return m_recordCount; }

            /**
             * Get file size in bytes
             */
            uint64_t getFileSize() const;

            // Static utility functions

            /**
             * Escape a string for CSV output
             */
            static std::string escapeCsv(const std::string &str);

            /**
             * Escape a string for JSON output
             */
            static std::string escapeJson(const std::string &str);

            /**
             * Generate filename with timestamp
             * @param prefix Filename prefix
             * @param format Export format (determines extension)
             * @return Filename like "prefix_20240115_143022.csv"
             */
            static std::string generateFilename(const std::string &prefix, ExportFormat format);

        private:
            std::string m_filePath;
            ExportFormat m_format;
            std::ofstream m_file;
            size_t m_recordCount;
            bool m_headerWritten;
            bool m_firstRecord; // For JSON array formatting

            /**
             * Write CSV record
             */
            bool writeCsvRecord(const LogRecord &record);

            /**
             * Write JSON record
             */
            bool writeJsonRecord(const LogRecord &record);

            /**
             * Write CSV stats
             */
            bool writeCsvStats(const StatsRecord &stats);

            /**
             * Write JSON stats
             */
            bool writeJsonStats(const StatsRecord &stats);
        };

        /**
         * Rotating log exporter - creates new files when size/time limits are reached
         */
        class RotatingLogExporter
        {
        public:
            /**
             * Construct rotating exporter
             * @param directory Output directory
             * @param prefix Filename prefix
             * @param format Export format
             * @param maxFileSizeMB Maximum file size in MB (0 = no limit)
             * @param rotateIntervalMinutes Rotation interval in minutes (0 = no time rotation)
             */
            RotatingLogExporter(
                const std::string &directory,
                const std::string &prefix,
                ExportFormat format,
                uint32_t maxFileSizeMB = 100,
                uint32_t rotateIntervalMinutes = 60);

            /**
             * Destructor
             */
            ~RotatingLogExporter();

            /**
             * Check if exporter is ready
             */
            bool isReady() const;

            /**
             * Write a log record (rotates file if needed)
             * @param record Log record
             * @return true on success
             */
            bool writeRecord(const LogRecord &record);

            /**
             * Force rotation to a new file
             * @return true on success
             */
            bool rotate();

            /**
             * Get total records written across all files
             */
            size_t getTotalRecordCount() const { return m_totalRecordCount; }

            /**
             * Get number of files created
             */
            size_t getFileCount() const { return m_fileCount; }

            /**
             * Flush current file
             */
            void flush();

        private:
            std::string m_directory;
            std::string m_prefix;
            ExportFormat m_format;
            uint64_t m_maxFileSize; // In bytes
            uint32_t m_rotateIntervalMs;

            LogExporter *m_currentExporter;
            uint64_t m_fileStartTime;
            size_t m_totalRecordCount;
            size_t m_fileCount;

            /**
             * Check if rotation is needed
             */
            bool needsRotation() const;

            /**
             * Create new exporter
             */
            bool createNewExporter();

            /**
             * Get current time in milliseconds
             */
            static uint64_t getCurrentTimeMs();
        };

    } // namespace log
} // namespace hindsight
