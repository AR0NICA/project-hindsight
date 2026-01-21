/**
 * Project Hindsight - Terminal UI Module
 *
 * Provides ANSI/VT100 escape sequence handling for Windows Console.
 * Enables colored output, cursor control, and Unicode box-drawing characters.
 */

#ifndef HINDSIGHT_UI_TERMINAL_H
#define HINDSIGHT_UI_TERMINAL_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <string>
#include <cstdint>

namespace hindsight
{
    namespace ui
    {

        /**
         * ANSI color codes for terminal output.
         * Supports both standard (30-37) and bright (90-97) colors.
         */
        enum class Color : uint8_t
        {
            Black = 0,
            Red = 1,
            Green = 2,
            Yellow = 3,
            Blue = 4,
            Magenta = 5,
            Cyan = 6,
            White = 7,
            Default = 9,

            // Bright variants (add 60 to base code)
            BrightBlack = 60,
            BrightRed = 61,
            BrightGreen = 62,
            BrightYellow = 63,
            BrightBlue = 64,
            BrightMagenta = 65,
            BrightCyan = 66,
            BrightWhite = 67
        };

        /**
         * Text style attributes.
         */
        enum class Style : uint8_t
        {
            Reset = 0,
            Bold = 1,
            Dim = 2,
            Italic = 3,
            Underline = 4,
            Blink = 5,
            Reverse = 7,
            Hidden = 8,
            Strikethrough = 9
        };

        /**
         * Terminal management class.
         * Handles console initialization, color output, and cursor control.
         *
         * Thread Safety: NOT thread-safe. All calls should be made from the UI thread.
         */
        class Terminal
        {
        public:
            /**
             * Initializes the terminal for ANSI escape sequence support.
             * Must be called before any other terminal operations.
             *
             * @return true if initialization successful, false otherwise
             */
            static bool initialize();

            /**
             * Restores the terminal to its original state.
             * Should be called before program exit.
             */
            static void shutdown();

            /**
             * Checks if the terminal has been successfully initialized.
             *
             * @return true if terminal is ready for use
             */
            static bool isInitialized();

            // --- Screen Control ---

            /**
             * Clears the entire screen and moves cursor to home position.
             */
            static void clearScreen();

            /**
             * Clears from cursor to end of line.
             */
            static void clearLine();

            /**
             * Moves cursor to specified position (1-based coordinates).
             *
             * @param row Row number (1 = top)
             * @param col Column number (1 = left)
             */
            static void moveCursor(int row, int col);

            /**
             * Hides the cursor.
             */
            static void hideCursor();

            /**
             * Shows the cursor.
             */
            static void showCursor();

            /**
             * Saves current cursor position.
             */
            static void saveCursorPosition();

            /**
             * Restores previously saved cursor position.
             */
            static void restoreCursorPosition();

            // --- Screen Buffer ---

            /**
             * Switches to alternate screen buffer (full-screen TUI mode).
             */
            static void enterAlternateScreen();

            /**
             * Returns to main screen buffer.
             */
            static void leaveAlternateScreen();

            // --- Color and Style ---

            /**
             * Sets foreground (text) color.
             *
             * @param color The color to set
             */
            static void setForeground(Color color);

            /**
             * Sets background color.
             *
             * @param color The color to set
             */
            static void setBackground(Color color);

            /**
             * Sets foreground color using RGB values (24-bit true color).
             *
             * @param r Red component (0-255)
             * @param g Green component (0-255)
             * @param b Blue component (0-255)
             */
            static void setForegroundRGB(uint8_t r, uint8_t g, uint8_t b);

            /**
             * Sets background color using RGB values (24-bit true color).
             *
             * @param r Red component (0-255)
             * @param g Green component (0-255)
             * @param b Blue component (0-255)
             */
            static void setBackgroundRGB(uint8_t r, uint8_t g, uint8_t b);

            /**
             * Sets text style attribute.
             *
             * @param style The style to apply
             */
            static void setStyle(Style style);

            /**
             * Resets all colors and styles to default.
             */
            static void resetStyle();

            // --- Terminal Info ---

            /**
             * Gets the current terminal width in characters.
             *
             * @return Number of columns, or 80 if unable to determine
             */
            static int getWidth();

            /**
             * Gets the current terminal height in characters.
             *
             * @return Number of rows, or 24 if unable to determine
             */
            static int getHeight();

            /**
             * Refreshes cached terminal dimensions.
             * Call this after detecting a resize event.
             */
            static void refreshSize();

            // --- Input ---

            /**
             * Checks if a key has been pressed (non-blocking).
             *
             * @return true if a key is available to read
             */
            static bool keyPressed();

            /**
             * Reads a single key press (blocking).
             *
             * @return The key code, or extended key codes for special keys
             */
            static int readKey();

            // --- Output Helpers ---

            /**
             * Writes a string at the specified position with optional color.
             *
             * @param row Row position (1-based)
             * @param col Column position (1-based)
             * @param text The text to write
             * @param fg Foreground color (default: no change)
             * @param bg Background color (default: no change)
             */
            static void writeAt(int row, int col, const std::string &text,
                                Color fg = Color::Default, Color bg = Color::Default);

            /**
             * Writes a string at the specified position with optional color (wide string).
             *
             * @param row Row position (1-based)
             * @param col Column position (1-based)
             * @param text The text to write (wide string for Unicode)
             * @param fg Foreground color (default: no change)
             * @param bg Background color (default: no change)
             */
            static void writeAt(int row, int col, const std::wstring &text,
                                Color fg = Color::Default, Color bg = Color::Default);

            /**
             * Flushes the output buffer to ensure all content is displayed.
             */
            static void flush();

        private:
            Terminal() = delete; // Static-only class

            static bool s_initialized;
            static HANDLE s_hStdOut;
            static HANDLE s_hStdIn;
            static DWORD s_originalOutMode;
            static DWORD s_originalInMode;
            static int s_width;
            static int s_height;
            static bool s_inAlternateScreen;
        };

        // --- ANSI Escape Sequence Constants ---

        namespace ansi
        {
            // Control Sequence Introducer
            constexpr const char *CSI = "\x1b[";

            // Screen control
            constexpr const char *CLEAR_SCREEN = "\x1b[2J";
            constexpr const char *CLEAR_LINE = "\x1b[K";
            constexpr const char *CURSOR_HOME = "\x1b[H";

            // Cursor visibility
            constexpr const char *CURSOR_HIDE = "\x1b[?25l";
            constexpr const char *CURSOR_SHOW = "\x1b[?25h";

            // Cursor position save/restore
            constexpr const char *CURSOR_SAVE = "\x1b[s";
            constexpr const char *CURSOR_RESTORE = "\x1b[u";

            // Alternate screen buffer
            constexpr const char *ALT_SCREEN_ENTER = "\x1b[?1049h";
            constexpr const char *ALT_SCREEN_LEAVE = "\x1b[?1049l";

            // Style reset
            constexpr const char *RESET = "\x1b[0m";
        }

        // --- Box Drawing Characters (Unicode) ---

        namespace box
        {
            // Single line box drawing
            constexpr const char *HORIZONTAL = "\u2500";   // -
            constexpr const char *VERTICAL = "\u2502";     // |
            constexpr const char *TOP_LEFT = "\u250C";     // +
            constexpr const char *TOP_RIGHT = "\u2510";    // +
            constexpr const char *BOTTOM_LEFT = "\u2514";  // +
            constexpr const char *BOTTOM_RIGHT = "\u2518"; // +
            constexpr const char *T_LEFT = "\u251C";       // |-
            constexpr const char *T_RIGHT = "\u2524";      // -|
            constexpr const char *T_TOP = "\u252C";        // T
            constexpr const char *T_BOTTOM = "\u2534";     // upside-down T
            constexpr const char *CROSS = "\u253C";        // +

            // Double line box drawing
            constexpr const char *DOUBLE_HORIZONTAL = "\u2550";
            constexpr const char *DOUBLE_VERTICAL = "\u2551";
            constexpr const char *DOUBLE_TOP_LEFT = "\u2554";
            constexpr const char *DOUBLE_TOP_RIGHT = "\u2557";
            constexpr const char *DOUBLE_BOTTOM_LEFT = "\u255A";
            constexpr const char *DOUBLE_BOTTOM_RIGHT = "\u255D";

            // Block elements for graphs
            constexpr const char *BLOCK_FULL = "\u2588"; // Full block
            constexpr const char *BLOCK_7_8 = "\u2587";
            constexpr const char *BLOCK_3_4 = "\u2586";
            constexpr const char *BLOCK_5_8 = "\u2585";
            constexpr const char *BLOCK_1_2 = "\u2584";
            constexpr const char *BLOCK_3_8 = "\u2583";
            constexpr const char *BLOCK_1_4 = "\u2582";
            constexpr const char *BLOCK_1_8 = "\u2581";

            // Arrows
            constexpr const char *ARROW_UP = "\u2191";
            constexpr const char *ARROW_DOWN = "\u2193";
            constexpr const char *ARROW_LEFT = "\u2190";
            constexpr const char *ARROW_RIGHT = "\u2192";
        }

    } // namespace ui
} // namespace hindsight

#endif // HINDSIGHT_UI_TERMINAL_H
