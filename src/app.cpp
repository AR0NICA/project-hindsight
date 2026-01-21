/**
 * Project Hindsight - Main Application Implementation
 */

#include "app.h"

#include <iostream>
#include <algorithm>
#include <conio.h>
#include <cstring>

namespace hindsight
{

    Application::Application()
        : m_logExporter(nullptr), m_viewMode(ViewMode::Overview), m_running(false), m_paused(false), m_totalBytesSent(0), m_totalBytesReceived(0), m_totalPacketsSent(0), m_totalPacketsReceived(0), m_lastUpdateTime(0), m_currentSendRate(0), m_currentRecvRate(0), m_selectedProcess(0), m_scrollOffset(0)
    {
        InitializeCriticalSection(&m_statsLock);
        m_sendHistory.reserve(HISTORY_SIZE);
        m_recvHistory.reserve(HISTORY_SIZE);
    }

    Application::~Application()
    {
        if (m_logExporter)
        {
            delete m_logExporter;
            m_logExporter = nullptr;
        }
        DeleteCriticalSection(&m_statsLock);
    }

    bool Application::initialize()
    {
        // Check for administrator privileges
        if (!isAdmin())
        {
            std::cerr << "Error: This application requires administrator privileges.\n";
            std::cerr << "Please run as Administrator.\n";
            return false;
        }

        // Initialize terminal
        if (!ui::Terminal::initialize())
        {
            std::cerr << "Error: Failed to initialize terminal.\n";
            return false;
        }

        // Configure graph renderer
        m_graphRenderer.setUseUnicode(m_config.useUnicode);

        // Initialize log exporter if enabled
        if (m_config.logToFile)
        {
            m_logExporter = new log::RotatingLogExporter(
                m_config.logPath,
                "hindsight",
                m_config.logFormat,
                100, // 100 MB max file size
                60   // Rotate every hour
            );

            if (!m_logExporter->isReady())
            {
                std::cerr << "Warning: Failed to create log file.\n";
            }
        }

        // Configure filter if specified
        if (!m_config.filterProcessName.empty())
        {
            m_filterEngine.filterByProcessName(m_config.filterProcessName);
        }
        if (m_config.filterPid != 0)
        {
            m_filterEngine.filterByPid(m_config.filterPid);
        }

        // Set up ETW event callback
        m_etwSession.setEventCallback([this](const etw::NetworkEvent &event)
                                      { this->onNetworkEvent(event); });

        m_lastUpdateTime = getCurrentTimeMs();

        return true;
    }

    bool Application::parseArgs(int argc, char *argv[])
    {
        for (int i = 1; i < argc; ++i)
        {
            std::string arg = argv[i];

            if (arg == "-h" || arg == "--help")
            {
                m_config.showHelp = true;
                return false;
            }
            else if (arg == "-l" || arg == "--log")
            {
                m_config.logToFile = true;
                if (i + 1 < argc && argv[i + 1][0] != '-')
                {
                    m_config.logPath = argv[++i];
                }
            }
            else if (arg == "-f" || arg == "--format")
            {
                if (i + 1 < argc)
                {
                    std::string fmt = argv[++i];
                    if (fmt == "json")
                    {
                        m_config.logFormat = log::ExportFormat::Json;
                    }
                    else
                    {
                        m_config.logFormat = log::ExportFormat::Csv;
                    }
                }
            }
            else if (arg == "-r" || arg == "--refresh")
            {
                if (i + 1 < argc)
                {
                    m_config.refreshRateMs = std::stoul(argv[++i]);
                }
            }
            else if (arg == "-p" || arg == "--pid")
            {
                if (i + 1 < argc)
                {
                    m_config.filterPid = std::stoul(argv[++i]);
                }
            }
            else if (arg == "-n" || arg == "--name")
            {
                if (i + 1 < argc)
                {
                    m_config.filterProcessName = argv[++i];
                }
            }
            else if (arg == "--no-unicode")
            {
                m_config.useUnicode = false;
            }
            else if (arg == "--no-graph")
            {
                m_config.showGraph = false;
            }
        }

        if (m_config.showHelp)
        {
            printUsage();
            return false;
        }

        return true;
    }

    int Application::run()
    {
        m_running = true;

        // Start ETW session
        if (!m_etwSession.start())
        {
            std::cerr << "Error: Failed to start ETW session.\n";
            std::cerr << m_etwSession.getLastError() << "\n";
            return 1;
        }

        // Enter alternate screen and hide cursor
        ui::Terminal::enterAlternateScreen();
        ui::Terminal::hideCursor();
        ui::Terminal::clearScreen();

        // Main loop
        uint64_t lastRender = 0;

        while (m_running)
        {
            // Handle input (non-blocking)
            handleInput();

            // Update stats periodically
            uint64_t now = getCurrentTimeMs();
            if (now - m_lastUpdateTime >= m_config.refreshRateMs)
            {
                if (!m_paused)
                {
                    updateStats();
                }
                m_lastUpdateTime = now;
            }

            // Render UI
            if (now - lastRender >= 100)
            { // Max 10 FPS
                render();
                lastRender = now;
            }

            // Small sleep to avoid busy-waiting
            Sleep(10);
        }

        // Cleanup
        m_etwSession.stop();
        ui::Terminal::showCursor();
        ui::Terminal::leaveAlternateScreen();
        ui::Terminal::shutdown();

        return 0;
    }

    void Application::stop()
    {
        m_running = false;
    }

    void Application::onNetworkEvent(const etw::NetworkEvent &event)
    {
        // Create filterable event for filter engine
        filter::FilterableEvent filterEvent;
        std::memset(&filterEvent, 0, sizeof(filterEvent));

        filterEvent.pid = event.processId;
        filterEvent.processName = m_processMapper.getProcessName(event.processId);
        filterEvent.protocol = (event.protocol == etw::Protocol::TCP) ? IPPROTO_TCP : IPPROTO_UDP;
        filterEvent.isOutbound = (event.eventKind == etw::TcpEventKind::Send);
        filterEvent.ipVersion = (event.localAddress.version == etw::IpVersion::IPv6) ? 6 : 4;

        // Copy addresses
        if (filterEvent.ipVersion == 4)
        {
            std::memcpy(filterEvent.localAddr, &event.localAddress.addr.v4, 4);
            std::memcpy(filterEvent.remoteAddr, &event.remoteAddress.addr.v4, 4);
        }
        else
        {
            std::memcpy(filterEvent.localAddr, event.localAddress.addr.v6, 16);
            std::memcpy(filterEvent.remoteAddr, event.remoteAddress.addr.v6, 16);
        }

        filterEvent.localPort = event.localPort;
        filterEvent.remotePort = event.remotePort;
        filterEvent.size = event.size;

        // Apply filter
        if (!m_filterEngine.evaluate(filterEvent))
        {
            return;
        }

        // Update statistics
        EnterCriticalSection(&m_statsLock);

        ProcessStats &stats = m_processStats[event.processId];
        if (stats.pid == 0)
        {
            stats.pid = event.processId;
            stats.processName = filterEvent.processName;
        }
        stats.lastActivity = event.timestamp;

        if (filterEvent.isOutbound)
        {
            stats.bytesSent += event.size;
            stats.packetsSent++;
            m_totalBytesSent += event.size;
            m_totalPacketsSent++;
        }
        else
        {
            stats.bytesReceived += event.size;
            stats.packetsReceived++;
            m_totalBytesReceived += event.size;
            m_totalPacketsReceived++;
        }

        LeaveCriticalSection(&m_statsLock);

        // Log to file if enabled
        if (m_logExporter && m_logExporter->isReady())
        {
            log::LogRecord record;
            record.timestamp = getCurrentTimeMs();
            record.pid = event.processId;
            record.processName = filterEvent.processName;
            record.protocol = filterEvent.protocol;
            record.isOutbound = filterEvent.isOutbound;
            record.ipVersion = filterEvent.ipVersion;
            record.localAddr = event.localAddress.toString();
            record.localPort = event.localPort;
            record.remoteAddr = event.remoteAddress.toString();
            record.remotePort = event.remotePort;
            record.size = event.size;

            m_logExporter->writeRecord(record);
        }
    }

    void Application::eventCallbackWrapper(const etw::NetworkEvent &event, void *context)
    {
        Application *app = static_cast<Application *>(context);
        app->onNetworkEvent(event);
    }

    void Application::updateStats()
    {
        EnterCriticalSection(&m_statsLock);

        // Calculate total rates
        uint64_t totalSent = 0, totalRecv = 0;
        for (auto &pair : m_processStats)
        {
            ProcessStats &stats = pair.second;

            // Calculate per-process rates
            stats.sendRate = stats.bytesSent - stats.lastBytesSent;
            stats.recvRate = stats.bytesReceived - stats.lastBytesReceived;
            stats.lastBytesSent = stats.bytesSent;
            stats.lastBytesReceived = stats.bytesReceived;

            totalSent += stats.sendRate;
            totalRecv += stats.recvRate;
        }

        m_currentSendRate = totalSent;
        m_currentRecvRate = totalRecv;

        // Update history
        m_sendHistory.push_back(m_currentSendRate);
        m_recvHistory.push_back(m_currentRecvRate);

        if (m_sendHistory.size() > HISTORY_SIZE)
        {
            m_sendHistory.erase(m_sendHistory.begin());
        }
        if (m_recvHistory.size() > HISTORY_SIZE)
        {
            m_recvHistory.erase(m_recvHistory.begin());
        }

        LeaveCriticalSection(&m_statsLock);
    }

    void Application::handleInput()
    {
        if (!ui::Terminal::keyPressed())
            return;

        int ch = ui::Terminal::readKey();

        switch (ch)
        {
        case 'q':
        case 'Q':
        case 27: // ESC
            stop();
            break;

        case ' ': // Space - pause/resume
            m_paused = !m_paused;
            break;

        case '1':
            m_viewMode = ViewMode::Overview;
            break;

        case '2':
            m_viewMode = ViewMode::ProcessList;
            break;

        case 'h':
        case 'H':
        case '?':
            m_viewMode = ViewMode::Help;
            break;

        case 'c':
        case 'C':
            // Clear statistics
            EnterCriticalSection(&m_statsLock);
            m_processStats.clear();
            m_totalBytesSent = 0;
            m_totalBytesReceived = 0;
            m_totalPacketsSent = 0;
            m_totalPacketsReceived = 0;
            m_sendHistory.clear();
            m_recvHistory.clear();
            LeaveCriticalSection(&m_statsLock);
            break;

        case 'f':
        case 'F':
            // Flush logs
            if (m_logExporter)
            {
                m_logExporter->flush();
            }
            break;
        }
    }

    void Application::render()
    {
        ui::Terminal::moveCursor(1, 1);

        switch (m_viewMode)
        {
        case ViewMode::Overview:
            renderOverview();
            break;
        case ViewMode::ProcessList:
            renderProcessList();
            break;
        case ViewMode::Help:
            renderHelp();
            break;
        }

        ui::Terminal::flush();
    }

    void Application::renderOverview()
    {
        int row = 1;
        int width = ui::Terminal::getWidth();

        // Header
        ui::Terminal::setForeground(ui::Color::Cyan);
        std::string header = " Project Hindsight - Network Traffic Monitor ";
        std::string border(width - header.length(), '-');
        ui::Terminal::writeAt(row++, 1, header + border);

        // Status line
        ui::Terminal::setForeground(ui::Color::White);
        std::string status = " Status: ";
        if (m_paused)
        {
            status += "PAUSED";
            ui::Terminal::writeAt(row, 1, status.substr(0, 9));
            ui::Terminal::setForeground(ui::Color::Yellow);
            ui::Terminal::writeAt(row, 10, "PAUSED");
        }
        else
        {
            ui::Terminal::writeAt(row, 1, status.substr(0, 9));
            ui::Terminal::setForeground(ui::Color::Green);
            ui::Terminal::writeAt(row, 10, "RUNNING");
        }

        ui::Terminal::setForeground(ui::Color::White);
        std::string rateInfo = "  |  Down: " + graph::GraphRenderer::formatRate(m_currentRecvRate) +
                               "  Up: " + graph::GraphRenderer::formatRate(m_currentSendRate);
        ui::Terminal::writeAt(row++, 18, rateInfo);
        row++;

        // Total statistics
        ui::Terminal::setForeground(ui::Color::Yellow);
        ui::Terminal::writeAt(row++, 1, " Total Traffic");
        ui::Terminal::resetStyle();

        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(row, 1, "   Downloaded: ");
        ui::Terminal::setForeground(ui::Color::Green);
        ui::Terminal::writeAt(row, 16, graph::GraphRenderer::formatBytes(m_totalBytesReceived));
        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(row++, 35, " (" + std::to_string(m_totalPacketsReceived) + " packets)");

        ui::Terminal::writeAt(row, 1, "   Uploaded:   ");
        ui::Terminal::setForeground(ui::Color::Blue);
        ui::Terminal::writeAt(row, 16, graph::GraphRenderer::formatBytes(m_totalBytesSent));
        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(row++, 35, " (" + std::to_string(m_totalPacketsSent) + " packets)");
        row++;

        // Graph
        if (m_config.showGraph && !m_recvHistory.empty())
        {
            ui::Terminal::setForeground(ui::Color::Yellow);
            ui::Terminal::writeAt(row++, 1, " Bandwidth History (last 60 seconds)");

            m_graphRenderer.setDimensions(width - 10, 1);

            ui::Terminal::setForeground(ui::Color::White);
            ui::Terminal::writeAt(row, 1, " Down: ");
            ui::Terminal::setForeground(ui::Color::Green);
            ui::Terminal::writeAt(row++, 8, m_graphRenderer.renderSparkline(m_recvHistory));

            ui::Terminal::setForeground(ui::Color::White);
            ui::Terminal::writeAt(row, 1, " Up:   ");
            ui::Terminal::setForeground(ui::Color::Blue);
            ui::Terminal::writeAt(row++, 8, m_graphRenderer.renderSparkline(m_sendHistory));
            row++;
        }

        // Top processes
        ui::Terminal::setForeground(ui::Color::Yellow);
        ui::Terminal::writeAt(row++, 1, " Top Processes");
        ui::Terminal::resetStyle();

        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(row++, 1, "   PID       Process                  Down Rate       Up Rate");

        // Get sorted stats
        EnterCriticalSection(&m_statsLock);
        std::vector<ProcessStats> statsList;
        for (const auto &pair : m_processStats)
        {
            statsList.push_back(pair.second);
        }
        LeaveCriticalSection(&m_statsLock);

        sortProcessStats(statsList);

        int shown = 0;
        for (const auto &stats : statsList)
        {
            if (shown >= 10)
                break;

            std::string pidStr = std::to_string(stats.pid);
            while (pidStr.length() < 8)
                pidStr += " ";

            std::string name = stats.processName;
            if (name.length() > 24)
                name = name.substr(0, 21) + "...";
            while (name.length() < 24)
                name += " ";

            std::string downRate = graph::GraphRenderer::formatRate(stats.recvRate);
            while (downRate.length() < 14)
                downRate += " ";

            std::string upRate = graph::GraphRenderer::formatRate(stats.sendRate);

            ui::Terminal::setForeground(ui::Color::White);
            ui::Terminal::writeAt(row, 1, "   " + pidStr + name);
            ui::Terminal::setForeground(ui::Color::Green);
            ui::Terminal::writeAt(row, 36, downRate);
            ui::Terminal::setForeground(ui::Color::Blue);
            ui::Terminal::writeAt(row, 52, upRate);
            row++;
            shown++;
        }

        // Footer
        int height = ui::Terminal::getHeight();
        ui::Terminal::setForeground(ui::Color::Cyan);
        ui::Terminal::writeAt(height - 1, 1, std::string(width, '-'));
        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(height, 1, " [1]Overview [2]Processes [H]Help | [Space]Pause [C]Clear [Q]Quit");
        ui::Terminal::resetStyle();
    }

    void Application::renderProcessList()
    {
        int row = 1;
        int width = ui::Terminal::getWidth();

        // Header
        ui::Terminal::setForeground(ui::Color::Cyan);
        ui::Terminal::writeAt(row++, 1, " Process List (sorted by total traffic)" + std::string(width - 40, ' '));
        ui::Terminal::resetStyle();
        row++;

        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(row++, 1, "   PID       Process                  Total Down      Total Up        Rate Down       Rate Up");
        ui::Terminal::writeAt(row++, 1, "   " + std::string(90, '-'));

        // Get sorted stats
        EnterCriticalSection(&m_statsLock);
        std::vector<ProcessStats> statsList;
        for (const auto &pair : m_processStats)
        {
            statsList.push_back(pair.second);
        }
        LeaveCriticalSection(&m_statsLock);

        sortProcessStats(statsList);

        int height = ui::Terminal::getHeight();
        int maxRows = height - 6;

        int shown = 0;
        for (const auto &stats : statsList)
        {
            if (shown >= maxRows)
                break;

            std::string pidStr = std::to_string(stats.pid);
            while (pidStr.length() < 8)
                pidStr += " ";

            std::string name = stats.processName;
            if (name.length() > 24)
                name = name.substr(0, 21) + "...";
            while (name.length() < 24)
                name += " ";

            std::string totalDown = graph::GraphRenderer::formatBytes(stats.bytesReceived);
            while (totalDown.length() < 14)
                totalDown += " ";

            std::string totalUp = graph::GraphRenderer::formatBytes(stats.bytesSent);
            while (totalUp.length() < 14)
                totalUp += " ";

            std::string rateDown = graph::GraphRenderer::formatRate(stats.recvRate);
            while (rateDown.length() < 14)
                rateDown += " ";

            std::string rateUp = graph::GraphRenderer::formatRate(stats.sendRate);

            ui::Terminal::setForeground(ui::Color::White);
            ui::Terminal::writeAt(row, 1, "   " + pidStr + name + totalDown + totalUp);
            ui::Terminal::setForeground(ui::Color::Green);
            ui::Terminal::writeAt(row, 68, rateDown);
            ui::Terminal::setForeground(ui::Color::Blue);
            ui::Terminal::writeAt(row, 84, rateUp);
            row++;
            shown++;
        }

        // Footer
        ui::Terminal::setForeground(ui::Color::Cyan);
        ui::Terminal::writeAt(height - 1, 1, std::string(width, '-'));
        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(height, 1, " [1]Overview [2]Processes [H]Help | [Space]Pause [C]Clear [Q]Quit");
        ui::Terminal::resetStyle();
    }

    void Application::renderHelp()
    {
        int row = 1;
        int width = ui::Terminal::getWidth();

        ui::Terminal::setForeground(ui::Color::Yellow);
        ui::Terminal::writeAt(row++, 1, " Help" + std::string(width - 5, ' '));
        ui::Terminal::resetStyle();
        row++;

        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(row++, 1, "   Keyboard Controls:");
        ui::Terminal::writeAt(row++, 1, "   -----------------");
        ui::Terminal::writeAt(row++, 1, "   1         - Overview (dashboard)");
        ui::Terminal::writeAt(row++, 1, "   2         - Process list");
        ui::Terminal::writeAt(row++, 1, "   Space     - Pause/Resume monitoring");
        ui::Terminal::writeAt(row++, 1, "   C         - Clear all statistics");
        ui::Terminal::writeAt(row++, 1, "   F         - Flush log file");
        ui::Terminal::writeAt(row++, 1, "   Q/ESC     - Quit");
        row++;
        ui::Terminal::writeAt(row++, 1, "   Command Line Options:");
        ui::Terminal::writeAt(row++, 1, "   --------------------");
        ui::Terminal::writeAt(row++, 1, "   -l, --log [path]   - Enable logging (default: current dir)");
        ui::Terminal::writeAt(row++, 1, "   -f, --format <fmt> - Log format: csv (default) or json");
        ui::Terminal::writeAt(row++, 1, "   -p, --pid <pid>    - Filter by process ID");
        ui::Terminal::writeAt(row++, 1, "   -n, --name <name>  - Filter by process name (regex)");
        ui::Terminal::writeAt(row++, 1, "   -r, --refresh <ms> - Refresh rate in milliseconds");
        ui::Terminal::writeAt(row++, 1, "   --no-unicode       - Use ASCII characters only");
        ui::Terminal::writeAt(row++, 1, "   --no-graph         - Disable bandwidth graph");
        row++;
        ui::Terminal::writeAt(row++, 1, "   Press any view key to return...");

        // Footer
        int height = ui::Terminal::getHeight();
        ui::Terminal::setForeground(ui::Color::Cyan);
        ui::Terminal::writeAt(height - 1, 1, std::string(width, '-'));
        ui::Terminal::setForeground(ui::Color::White);
        ui::Terminal::writeAt(height, 1, " [1]Overview [2]Processes [H]Help | [Space]Pause [C]Clear [Q]Quit");
        ui::Terminal::resetStyle();
    }

    void Application::sortProcessStats(std::vector<ProcessStats> &stats)
    {
        std::sort(stats.begin(), stats.end(),
                  [](const ProcessStats &a, const ProcessStats &b)
                  {
                      uint64_t totalA = a.bytesSent + a.bytesReceived;
                      uint64_t totalB = b.bytesSent + b.bytesReceived;
                      return totalA > totalB;
                  });
    }

    uint64_t Application::getCurrentTimeMs()
    {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);

        ULARGE_INTEGER uli;
        uli.LowPart = ft.dwLowDateTime;
        uli.HighPart = ft.dwHighDateTime;

        const uint64_t EPOCH_DIFF = 116444736000000000ULL;
        return (uli.QuadPart - EPOCH_DIFF) / 10000;
    }

    bool Application::isAdmin()
    {
        BOOL isAdmin = FALSE;
        PSID adminGroup = nullptr;

        SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
        if (AllocateAndInitializeSid(&ntAuthority, 2,
                                     SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
                                     0, 0, 0, 0, 0, 0, &adminGroup))
        {
            CheckTokenMembership(nullptr, adminGroup, &isAdmin);
            FreeSid(adminGroup);
        }

        return isAdmin != FALSE;
    }

    void Application::printUsage()
    {
        std::cout << "Project Hindsight - Windows Network Traffic Monitor\n";
        std::cout << "Usage: hindsight [options]\n";
        std::cout << "\n";
        std::cout << "Options:\n";
        std::cout << "  -h, --help            Show this help message\n";
        std::cout << "  -l, --log [path]      Enable logging to file (default: current directory)\n";
        std::cout << "  -f, --format <fmt>    Log format: csv (default) or json\n";
        std::cout << "  -p, --pid <pid>       Filter by process ID\n";
        std::cout << "  -n, --name <pattern>  Filter by process name (regex pattern)\n";
        std::cout << "  -r, --refresh <ms>    Refresh rate in milliseconds (default: 1000)\n";
        std::cout << "  --no-unicode          Use ASCII characters only\n";
        std::cout << "  --no-graph            Disable bandwidth graph display\n";
        std::cout << "\n";
        std::cout << "Examples:\n";
        std::cout << "  hindsight                          Start monitoring all traffic\n";
        std::cout << "  hindsight -l logs -f json          Log to 'logs' directory in JSON format\n";
        std::cout << "  hindsight -n \"chrome.*\"            Monitor only Chrome processes\n";
        std::cout << "  hindsight -p 1234                  Monitor only process with PID 1234\n";
        std::cout << "\n";
        std::cout << "Note: This application requires administrator privileges.\n";
    }

} // namespace hindsight
