/**
 * Project Hindsight - Log Export Implementation
 */

#include "log_export.h"

#include <sstream>
#include <iomanip>
#include <ctime>

// MinGW compatibility: localtime_s may not be available
#ifndef _MSC_VER
#define localtime_s(result, timer) (*(result) = *localtime(timer), 0)
#endif

namespace hindsight
{
    namespace log
    {

        // ============================================================================
        // LogRecord Implementation
        // ============================================================================

        std::string LogRecord::protocolName() const
        {
            switch (protocol)
            {
            case 6:
                return "TCP"; // IPPROTO_TCP
            case 17:
                return "UDP"; // IPPROTO_UDP
            default:
                return "UNKNOWN";
            }
        }

        std::string LogRecord::directionString() const
        {
            return isOutbound ? "OUT" : "IN";
        }

        std::string LogRecord::timestampString() const
        {
            // Convert milliseconds to seconds
            time_t secs = static_cast<time_t>(timestamp / 1000);
            uint32_t ms = static_cast<uint32_t>(timestamp % 1000);

            struct tm timeinfo;
            localtime_s(&timeinfo, &secs);

            std::ostringstream oss;
            oss << std::setfill('0')
                << std::setw(4) << (timeinfo.tm_year + 1900) << "-"
                << std::setw(2) << (timeinfo.tm_mon + 1) << "-"
                << std::setw(2) << timeinfo.tm_mday << "T"
                << std::setw(2) << timeinfo.tm_hour << ":"
                << std::setw(2) << timeinfo.tm_min << ":"
                << std::setw(2) << timeinfo.tm_sec << "."
                << std::setw(3) << ms;

            return oss.str();
        }

        // ============================================================================
        // LogExporter Implementation
        // ============================================================================

        LogExporter::LogExporter(const std::string &filePath, ExportFormat format)
            : m_filePath(filePath), m_format(format), m_recordCount(0), m_headerWritten(false), m_firstRecord(true)
        {
            m_file.open(filePath, std::ios::out | std::ios::trunc);
        }

        LogExporter::~LogExporter()
        {
            if (m_file.is_open())
            {
                writeFooter();
                m_file.close();
            }
        }

        bool LogExporter::writeHeader()
        {
            if (!m_file.is_open() || m_headerWritten)
            {
                return false;
            }

            if (m_format == ExportFormat::Csv)
            {
                m_file << "timestamp,pid,process_name,protocol,direction,"
                       << "ip_version,local_addr,local_port,remote_addr,remote_port,size\n";
            }
            else
            {
                // JSON array start
                m_file << "[\n";
            }

            m_headerWritten = true;
            return true;
        }

        bool LogExporter::writeRecord(const LogRecord &record)
        {
            if (!m_file.is_open())
            {
                return false;
            }

            if (!m_headerWritten)
            {
                writeHeader();
            }

            bool success = false;
            if (m_format == ExportFormat::Csv)
            {
                success = writeCsvRecord(record);
            }
            else
            {
                success = writeJsonRecord(record);
            }

            if (success)
            {
                m_recordCount++;
                m_firstRecord = false;
            }

            return success;
        }

        size_t LogExporter::writeRecords(const std::vector<LogRecord> &records)
        {
            size_t count = 0;
            for (const auto &record : records)
            {
                if (writeRecord(record))
                {
                    count++;
                }
            }
            return count;
        }

        bool LogExporter::writeStats(const StatsRecord &stats)
        {
            if (!m_file.is_open())
            {
                return false;
            }

            if (m_format == ExportFormat::Csv)
            {
                return writeCsvStats(stats);
            }
            else
            {
                return writeJsonStats(stats);
            }
        }

        bool LogExporter::writeFooter()
        {
            if (!m_file.is_open())
            {
                return false;
            }

            if (m_format == ExportFormat::Json && m_headerWritten)
            {
                // Close JSON array
                m_file << "\n]";
            }

            return true;
        }

        void LogExporter::flush()
        {
            if (m_file.is_open())
            {
                m_file.flush();
            }
        }

        void LogExporter::close()
        {
            if (m_file.is_open())
            {
                writeFooter();
                m_file.close();
            }
        }

        uint64_t LogExporter::getFileSize() const
        {
            if (!m_file.is_open())
            {
                return 0;
            }

            // Get current position
            auto currentPos = const_cast<std::ofstream &>(m_file).tellp();
            return static_cast<uint64_t>(currentPos);
        }

        bool LogExporter::writeCsvRecord(const LogRecord &record)
        {
            m_file << record.timestampString() << ","
                   << record.pid << ","
                   << escapeCsv(record.processName) << ","
                   << record.protocolName() << ","
                   << record.directionString() << ","
                   << static_cast<int>(record.ipVersion) << ","
                   << record.localAddr << ","
                   << record.localPort << ","
                   << record.remoteAddr << ","
                   << record.remotePort << ","
                   << record.size << "\n";

            return m_file.good();
        }

        bool LogExporter::writeJsonRecord(const LogRecord &record)
        {
            if (!m_firstRecord)
            {
                m_file << ",\n";
            }

            m_file << "  {\n"
                   << "    \"timestamp\": \"" << record.timestampString() << "\",\n"
                   << "    \"pid\": " << record.pid << ",\n"
                   << "    \"process_name\": \"" << escapeJson(record.processName) << "\",\n"
                   << "    \"protocol\": \"" << record.protocolName() << "\",\n"
                   << "    \"direction\": \"" << record.directionString() << "\",\n"
                   << "    \"ip_version\": " << static_cast<int>(record.ipVersion) << ",\n"
                   << "    \"local_addr\": \"" << record.localAddr << "\",\n"
                   << "    \"local_port\": " << record.localPort << ",\n"
                   << "    \"remote_addr\": \"" << record.remoteAddr << "\",\n"
                   << "    \"remote_port\": " << record.remotePort << ",\n"
                   << "    \"size\": " << record.size << "\n"
                   << "  }";

            return m_file.good();
        }

        bool LogExporter::writeCsvStats(const StatsRecord &stats)
        {
            time_t startSecs = static_cast<time_t>(stats.startTime / 1000);
            time_t endSecs = static_cast<time_t>(stats.endTime / 1000);

            struct tm startTm, endTm;
            localtime_s(&startTm, &startSecs);
            localtime_s(&endTm, &endSecs);

            std::ostringstream startStr, endStr;
            startStr << std::setfill('0')
                     << std::setw(4) << (startTm.tm_year + 1900) << "-"
                     << std::setw(2) << (startTm.tm_mon + 1) << "-"
                     << std::setw(2) << startTm.tm_mday << " "
                     << std::setw(2) << startTm.tm_hour << ":"
                     << std::setw(2) << startTm.tm_min << ":"
                     << std::setw(2) << startTm.tm_sec;

            endStr << std::setfill('0')
                   << std::setw(4) << (endTm.tm_year + 1900) << "-"
                   << std::setw(2) << (endTm.tm_mon + 1) << "-"
                   << std::setw(2) << endTm.tm_mday << " "
                   << std::setw(2) << endTm.tm_hour << ":"
                   << std::setw(2) << endTm.tm_min << ":"
                   << std::setw(2) << endTm.tm_sec;

            m_file << startStr.str() << ","
                   << endStr.str() << ","
                   << stats.pid << ","
                   << escapeCsv(stats.processName) << ","
                   << stats.bytesSent << ","
                   << stats.bytesReceived << ","
                   << stats.packetsSent << ","
                   << stats.packetsReceived << ","
                   << stats.connections << "\n";

            return m_file.good();
        }

        bool LogExporter::writeJsonStats(const StatsRecord &stats)
        {
            if (!m_firstRecord)
            {
                m_file << ",\n";
            }

            m_file << "  {\n"
                   << "    \"start_time\": " << stats.startTime << ",\n"
                   << "    \"end_time\": " << stats.endTime << ",\n"
                   << "    \"pid\": " << stats.pid << ",\n"
                   << "    \"process_name\": \"" << escapeJson(stats.processName) << "\",\n"
                   << "    \"bytes_sent\": " << stats.bytesSent << ",\n"
                   << "    \"bytes_received\": " << stats.bytesReceived << ",\n"
                   << "    \"packets_sent\": " << stats.packetsSent << ",\n"
                   << "    \"packets_received\": " << stats.packetsReceived << ",\n"
                   << "    \"connections\": " << stats.connections << "\n"
                   << "  }";

            m_firstRecord = false;
            return m_file.good();
        }

        std::string LogExporter::escapeCsv(const std::string &str)
        {
            // If string contains comma, quote, or newline, wrap in quotes and escape internal quotes
            bool needsQuoting = false;
            for (char c : str)
            {
                if (c == ',' || c == '"' || c == '\n' || c == '\r')
                {
                    needsQuoting = true;
                    break;
                }
            }

            if (!needsQuoting)
            {
                return str;
            }

            std::ostringstream oss;
            oss << '"';
            for (char c : str)
            {
                if (c == '"')
                {
                    oss << "\"\""; // Escape quote with double quote
                }
                else
                {
                    oss << c;
                }
            }
            oss << '"';

            return oss.str();
        }

        std::string LogExporter::escapeJson(const std::string &str)
        {
            std::ostringstream oss;
            for (char c : str)
            {
                switch (c)
                {
                case '"':
                    oss << "\\\"";
                    break;
                case '\\':
                    oss << "\\\\";
                    break;
                case '\b':
                    oss << "\\b";
                    break;
                case '\f':
                    oss << "\\f";
                    break;
                case '\n':
                    oss << "\\n";
                    break;
                case '\r':
                    oss << "\\r";
                    break;
                case '\t':
                    oss << "\\t";
                    break;
                default:
                    if (static_cast<unsigned char>(c) < 32)
                    {
                        // Control character - escape as \uXXXX
                        oss << "\\u" << std::hex << std::setfill('0') << std::setw(4)
                            << static_cast<int>(static_cast<unsigned char>(c));
                    }
                    else
                    {
                        oss << c;
                    }
                    break;
                }
            }
            return oss.str();
        }

        std::string LogExporter::generateFilename(const std::string &prefix, ExportFormat format)
        {
            time_t now = time(nullptr);
            struct tm timeinfo;
            localtime_s(&timeinfo, &now);

            std::ostringstream oss;
            oss << prefix << "_"
                << std::setfill('0')
                << std::setw(4) << (timeinfo.tm_year + 1900)
                << std::setw(2) << (timeinfo.tm_mon + 1)
                << std::setw(2) << timeinfo.tm_mday << "_"
                << std::setw(2) << timeinfo.tm_hour
                << std::setw(2) << timeinfo.tm_min
                << std::setw(2) << timeinfo.tm_sec
                << (format == ExportFormat::Csv ? ".csv" : ".json");

            return oss.str();
        }

        // ============================================================================
        // RotatingLogExporter Implementation
        // ============================================================================

        RotatingLogExporter::RotatingLogExporter(
            const std::string &directory,
            const std::string &prefix,
            ExportFormat format,
            uint32_t maxFileSizeMB,
            uint32_t rotateIntervalMinutes)
            : m_directory(directory), m_prefix(prefix), m_format(format), m_maxFileSize(static_cast<uint64_t>(maxFileSizeMB) * 1024 * 1024), m_rotateIntervalMs(rotateIntervalMinutes * 60 * 1000), m_currentExporter(nullptr), m_fileStartTime(0), m_totalRecordCount(0), m_fileCount(0)
        {
            createNewExporter();
        }

        RotatingLogExporter::~RotatingLogExporter()
        {
            if (m_currentExporter)
            {
                delete m_currentExporter;
                m_currentExporter = nullptr;
            }
        }

        bool RotatingLogExporter::isReady() const
        {
            return m_currentExporter && m_currentExporter->isOpen();
        }

        bool RotatingLogExporter::writeRecord(const LogRecord &record)
        {
            if (needsRotation())
            {
                rotate();
            }

            if (!isReady())
            {
                return false;
            }

            if (m_currentExporter->writeRecord(record))
            {
                m_totalRecordCount++;
                return true;
            }

            return false;
        }

        bool RotatingLogExporter::rotate()
        {
            if (m_currentExporter)
            {
                m_currentExporter->close();
                delete m_currentExporter;
                m_currentExporter = nullptr;
            }

            return createNewExporter();
        }

        void RotatingLogExporter::flush()
        {
            if (m_currentExporter)
            {
                m_currentExporter->flush();
            }
        }

        bool RotatingLogExporter::needsRotation() const
        {
            if (!m_currentExporter || !m_currentExporter->isOpen())
            {
                return true;
            }

            // Check file size
            if (m_maxFileSize > 0 && m_currentExporter->getFileSize() >= m_maxFileSize)
            {
                return true;
            }

            // Check time interval
            if (m_rotateIntervalMs > 0)
            {
                uint64_t now = getCurrentTimeMs();
                if (now - m_fileStartTime >= m_rotateIntervalMs)
                {
                    return true;
                }
            }

            return false;
        }

        bool RotatingLogExporter::createNewExporter()
        {
            std::string filename = LogExporter::generateFilename(m_prefix, m_format);
            std::string fullPath = m_directory;

            // Ensure directory separator
            if (!fullPath.empty() && fullPath.back() != '\\' && fullPath.back() != '/')
            {
                fullPath += '\\';
            }
            fullPath += filename;

            m_currentExporter = new LogExporter(fullPath, m_format);

            if (m_currentExporter->isOpen())
            {
                m_currentExporter->writeHeader();
                m_fileStartTime = getCurrentTimeMs();
                m_fileCount++;
                return true;
            }

            delete m_currentExporter;
            m_currentExporter = nullptr;
            return false;
        }

        uint64_t RotatingLogExporter::getCurrentTimeMs()
        {
            FILETIME ft;
            GetSystemTimeAsFileTime(&ft);

            ULARGE_INTEGER uli;
            uli.LowPart = ft.dwLowDateTime;
            uli.HighPart = ft.dwHighDateTime;

            // Convert 100-nanosecond intervals since 1601 to milliseconds since 1970
            const uint64_t EPOCH_DIFF = 116444736000000000ULL;
            return (uli.QuadPart - EPOCH_DIFF) / 10000;
        }

    } // namespace log
} // namespace hindsight
