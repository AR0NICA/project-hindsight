/**
 * Project Hindsight - Main Entry Point
 * Windows CLI Network Traffic Monitor
 *
 * Usage: hindsight [options]
 * Run with --help for detailed usage information.
 *
 * IMPORTANT: This application requires administrator privileges.
 */

#include "src/app.h"
#include <iostream>

// Global application pointer for signal handling
static hindsight::Application *g_app = nullptr;

// Console control handler
BOOL WINAPI ConsoleHandler(DWORD ctrlType)
{
    if (g_app)
    {
        g_app->stop();
    }
    return TRUE;
}

int main(int argc, char *argv[])
{
    // Create application
    hindsight::Application app;
    g_app = &app;

    // Set up console control handler
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    // Parse command line arguments
    if (!app.parseArgs(argc, argv))
    {
        // Help was shown or error occurred
        return 0;
    }

    // Initialize
    if (!app.initialize())
    {
        return 1;
    }

    // Run
    int result = app.run();

    g_app = nullptr;
    return result;
}
