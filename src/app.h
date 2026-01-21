/**
 * Project Hindsight - Main Application
 * Windows CLI Network Traffic Monitor
 */

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstdint>
#include <string>
#include <vector>
#include <atomic>
#include <map>

#include "ui/terminal.h"
#include "utils/ring_buffer.h"
#include "etw/events.h"
#include "etw/session.h"
#include "network/udp_session.h"
#include "network/process_mapper.h"
#include "filter/filter.h"
#include "graph/graph.h"
#include "log/log_export.h"

namespace hindsight
{

    /**
     * Per-process traffic statistics
     */
    struct ProcessStats
    {
        uint32_t pid = 0;
        std::string processName;
        uint64_t bytesSent = 0;
        uint64_t bytesReceived = 0;
        uint64_t packetsSent = 0;
        uint64_t packetsReceived = 0;
        uint64_t lastActivity = 0;
        uint64_t sendRate = 0;
        uint64_t recvRate = 0;
        uint64_t lastBytesSent = 0;
        uint64_t lastBytesReceived = 0;
    };

    /**
     * Application configuration
     */
    struct AppConfig
    {
        bool showHelp = false;
        bool logToFile = false;
        std::string logPath = ".";
        log::ExportFormat logFormat = log::ExportFormat::Csv;
        uint32_t refreshRateMs = 1000;
        bool showGraph = true;
        bool useUnicode = true;
        std::string filterProcessName;
        uint32_t filterPid = 0;
    };

    /**
     * View mode
     */
    enum class ViewMode
    {
        Overview,
        ProcessList,
        Help
    };

    /**
     * Main application class
     */
    class Application
    {
    public:
        Application();
        ~Application();

        bool initialize();
        bool parseArgs(int argc, char *argv[]);
        int run();
        void stop();
        bool isRunning() const { return m_running; }

    private:
        // Components
        etw::EtwSession m_etwSession;
        network::UdpSessionManager m_udpSessionManager;
        network::ProcessMapper m_processMapper;
        filter::FilterEngine m_filterEngine;
        graph::GraphRenderer m_graphRenderer;
        log::RotatingLogExporter *m_logExporter;

        // State
        AppConfig m_config;
        ViewMode m_viewMode;
        std::atomic<bool> m_running;
        std::atomic<bool> m_paused;

        // Statistics
        std::map<uint32_t, ProcessStats> m_processStats;
        CRITICAL_SECTION m_statsLock;

        // Total counters
        uint64_t m_totalBytesSent;
        uint64_t m_totalBytesReceived;
        uint64_t m_totalPacketsSent;
        uint64_t m_totalPacketsReceived;

        // Rate tracking
        uint64_t m_lastUpdateTime;
        uint64_t m_currentSendRate;
        uint64_t m_currentRecvRate;

        // History for graphs
        std::vector<uint64_t> m_sendHistory;
        std::vector<uint64_t> m_recvHistory;
        static const size_t HISTORY_SIZE = 60;

        // UI state
        int m_selectedProcess;
        int m_scrollOffset;

        void onNetworkEvent(const etw::NetworkEvent &event);
        static void eventCallbackWrapper(const etw::NetworkEvent &event, void *context);

        void updateStats();
        void handleInput();
        void render();
        void renderOverview();
        void renderProcessList();
        void renderHelp();

        void sortProcessStats(std::vector<ProcessStats> &stats);

        static uint64_t getCurrentTimeMs();
        static bool isAdmin();
        static void printUsage();
    };

} // namespace hindsight
