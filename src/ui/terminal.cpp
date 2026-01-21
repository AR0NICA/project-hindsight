/**
 * Project Hindsight - Terminal UI Implementation
 *
 * Implementation of ANSI/VT100 terminal control for Windows.
 */

#include "terminal.h"

#include <iostream>
#include <cstdio>
#include <conio.h>

// Define VT processing constants if not available (MinGW compatibility)
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

#ifndef DISABLE_NEWLINE_AUTO_RETURN
#define DISABLE_NEWLINE_AUTO_RETURN 0x0008
#endif

namespace hindsight
{
    namespace ui
    {

        // Static member initialization
        bool Terminal::s_initialized = false;
        HANDLE Terminal::s_hStdOut = INVALID_HANDLE_VALUE;
        HANDLE Terminal::s_hStdIn = INVALID_HANDLE_VALUE;
        DWORD Terminal::s_originalOutMode = 0;
        DWORD Terminal::s_originalInMode = 0;
        int Terminal::s_width = 80;
        int Terminal::s_height = 24;
        bool Terminal::s_inAlternateScreen = false;

        bool Terminal::initialize()
        {
            if (s_initialized)
            {
                return true;
            }

            // Get standard handles
            s_hStdOut = GetStdHandle(STD_OUTPUT_HANDLE);
            s_hStdIn = GetStdHandle(STD_INPUT_HANDLE);

            if (s_hStdOut == INVALID_HANDLE_VALUE || s_hStdIn == INVALID_HANDLE_VALUE)
            {
                return false;
            }

            // Save original console modes for restoration on shutdown
            if (!GetConsoleMode(s_hStdOut, &s_originalOutMode))
            {
                return false;
            }
            if (!GetConsoleMode(s_hStdIn, &s_originalInMode))
            {
                return false;
            }

            // Enable Virtual Terminal Processing for ANSI escape sequences
            // ENABLE_VIRTUAL_TERMINAL_PROCESSING (0x0004) enables ANSI/VT100 sequences
            // DISABLE_NEWLINE_AUTO_RETURN (0x0008) prevents auto CR on LF
            DWORD outMode = s_originalOutMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            if (!SetConsoleMode(s_hStdOut, outMode))
            {
                // VT processing not supported (Windows < 10 Anniversary Update)
                // Fall back without ANSI support - colors won't work
                // but the program can still function
            }

            // Enable input processing
            // ENABLE_EXTENDED_FLAGS is needed to disable quick edit mode
            DWORD inMode = ENABLE_EXTENDED_FLAGS | ENABLE_MOUSE_INPUT;
            SetConsoleMode(s_hStdIn, inMode);

            // Set console output code page to UTF-8 for Unicode support
            SetConsoleOutputCP(CP_UTF8);
            SetConsoleCP(CP_UTF8);

            // Get initial terminal size
            refreshSize();

            s_initialized = true;
            return true;
        }

        void Terminal::shutdown()
        {
            if (!s_initialized)
            {
                return;
            }

            // Leave alternate screen if we're in it
            if (s_inAlternateScreen)
            {
                leaveAlternateScreen();
            }

            // Show cursor in case it was hidden
            showCursor();

            // Reset all styles
            resetStyle();

            // Restore original console modes
            if (s_hStdOut != INVALID_HANDLE_VALUE)
            {
                SetConsoleMode(s_hStdOut, s_originalOutMode);
            }
            if (s_hStdIn != INVALID_HANDLE_VALUE)
            {
                SetConsoleMode(s_hStdIn, s_originalInMode);
            }

            s_initialized = false;
        }

        bool Terminal::isInitialized()
        {
            return s_initialized;
        }

        void Terminal::clearScreen()
        {
            std::cout << ansi::CLEAR_SCREEN << ansi::CURSOR_HOME;
            std::cout.flush();
        }

        void Terminal::clearLine()
        {
            std::cout << ansi::CLEAR_LINE;
        }

        void Terminal::moveCursor(int row, int col)
        {
            // ANSI cursor position: ESC[<row>;<col>H
            std::cout << ansi::CSI << row << ";" << col << "H";
        }

        void Terminal::hideCursor()
        {
            std::cout << ansi::CURSOR_HIDE;
            std::cout.flush();
        }

        void Terminal::showCursor()
        {
            std::cout << ansi::CURSOR_SHOW;
            std::cout.flush();
        }

        void Terminal::saveCursorPosition()
        {
            std::cout << ansi::CURSOR_SAVE;
        }

        void Terminal::restoreCursorPosition()
        {
            std::cout << ansi::CURSOR_RESTORE;
        }

        void Terminal::enterAlternateScreen()
        {
            if (!s_inAlternateScreen)
            {
                std::cout << ansi::ALT_SCREEN_ENTER;
                std::cout.flush();
                s_inAlternateScreen = true;
            }
        }

        void Terminal::leaveAlternateScreen()
        {
            if (s_inAlternateScreen)
            {
                std::cout << ansi::ALT_SCREEN_LEAVE;
                std::cout.flush();
                s_inAlternateScreen = false;
            }
        }

        void Terminal::setForeground(Color color)
        {
            uint8_t code = static_cast<uint8_t>(color);
            if (code >= 60)
            {
                // Bright colors: 90-97
                std::cout << ansi::CSI << (90 + (code - 60)) << "m";
            }
            else
            {
                // Standard colors: 30-37, default: 39
                std::cout << ansi::CSI << (30 + code) << "m";
            }
        }

        void Terminal::setBackground(Color color)
        {
            uint8_t code = static_cast<uint8_t>(color);
            if (code >= 60)
            {
                // Bright colors: 100-107
                std::cout << ansi::CSI << (100 + (code - 60)) << "m";
            }
            else
            {
                // Standard colors: 40-47, default: 49
                std::cout << ansi::CSI << (40 + code) << "m";
            }
        }

        void Terminal::setForegroundRGB(uint8_t r, uint8_t g, uint8_t b)
        {
            // 24-bit true color: ESC[38;2;<r>;<g>;<b>m
            std::cout << ansi::CSI << "38;2;" << (int)r << ";" << (int)g << ";" << (int)b << "m";
        }

        void Terminal::setBackgroundRGB(uint8_t r, uint8_t g, uint8_t b)
        {
            // 24-bit true color: ESC[48;2;<r>;<g>;<b>m
            std::cout << ansi::CSI << "48;2;" << (int)r << ";" << (int)g << ";" << (int)b << "m";
        }

        void Terminal::setStyle(Style style)
        {
            std::cout << ansi::CSI << static_cast<int>(style) << "m";
        }

        void Terminal::resetStyle()
        {
            std::cout << ansi::RESET;
        }

        int Terminal::getWidth()
        {
            return s_width;
        }

        int Terminal::getHeight()
        {
            return s_height;
        }

        void Terminal::refreshSize()
        {
            CONSOLE_SCREEN_BUFFER_INFO csbi;
            if (GetConsoleScreenBufferInfo(s_hStdOut, &csbi))
            {
                s_width = csbi.srWindow.Right - csbi.srWindow.Left + 1;
                s_height = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
            }
        }

        bool Terminal::keyPressed()
        {
            return _kbhit() != 0;
        }

        int Terminal::readKey()
        {
            int ch = _getch();

            // Extended key (arrow keys, function keys, etc.)
            // First byte is 0 or 224, followed by the actual key code
            if (ch == 0 || ch == 224)
            {
                int ext = _getch();
                // Return extended key code with high bit set
                return 0x100 | ext;
            }

            return ch;
        }

        void Terminal::writeAt(int row, int col, const std::string &text,
                               Color fg, Color bg)
        {
            moveCursor(row, col);
            if (fg != Color::Default)
            {
                setForeground(fg);
            }
            if (bg != Color::Default)
            {
                setBackground(bg);
            }
            std::cout << text;
            if (fg != Color::Default || bg != Color::Default)
            {
                resetStyle();
            }
        }

        void Terminal::writeAt(int row, int col, const std::wstring &text,
                               Color fg, Color bg)
        {
            moveCursor(row, col);
            if (fg != Color::Default)
            {
                setForeground(fg);
            }
            if (bg != Color::Default)
            {
                setBackground(bg);
            }
            std::wcout << text;
            if (fg != Color::Default || bg != Color::Default)
            {
                resetStyle();
            }
        }

        void Terminal::flush()
        {
            std::cout.flush();
        }

    } // namespace ui
} // namespace hindsight
