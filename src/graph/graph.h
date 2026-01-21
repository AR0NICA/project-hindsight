/**
 * Project Hindsight - ASCII Graph Renderer
 * Real-time bandwidth visualization using Unicode block characters
 */

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>

namespace hindsight
{
    namespace graph
    {

        /**
         * Graph style for rendering
         */
        enum class GraphStyle
        {
            Bars,   // Vertical bars using block characters
            Line,   // Connected line graph
            Filled, // Filled area graph
            Dots    // Scatter plot style
        };

        /**
         * Color scheme for graphs
         */
        enum class GraphColor
        {
            Green,  // Green for download/inbound
            Blue,   // Blue for upload/outbound
            Cyan,   // Cyan for combined
            Yellow, // Yellow for warnings
            Red,    // Red for alerts
            White   // White/default
        };

        /**
         * Unicode block characters for vertical bar graphs
         * From empty to full: space, lower 1/8, 1/4, 3/8, 1/2, 5/8, 3/4, 7/8, full
         */
        namespace blocks
        {
            constexpr const char *EMPTY = " ";
            constexpr const char *BLOCK_1 = "\xE2\x96\x81"; // Lower 1/8 block
            constexpr const char *BLOCK_2 = "\xE2\x96\x82"; // Lower 1/4 block
            constexpr const char *BLOCK_3 = "\xE2\x96\x83"; // Lower 3/8 block
            constexpr const char *BLOCK_4 = "\xE2\x96\x84"; // Lower 1/2 block
            constexpr const char *BLOCK_5 = "\xE2\x96\x85"; // Lower 5/8 block
            constexpr const char *BLOCK_6 = "\xE2\x96\x86"; // Lower 3/4 block
            constexpr const char *BLOCK_7 = "\xE2\x96\x87"; // Lower 7/8 block
            constexpr const char *FULL = "\xE2\x96\x88";    // Full block

            // Alternative ASCII fallback
            constexpr const char *ASCII_EMPTY = " ";
            constexpr const char *ASCII_LOW = "_";
            constexpr const char *ASCII_MED = "=";
            constexpr const char *ASCII_HIGH = "#";
            constexpr const char *ASCII_FULL = "#";
        }

        /**
         * Braille characters for high-resolution dot patterns (2x4 grid per character)
         */
        namespace braille
        {
            // Braille base: U+2800
            constexpr uint16_t BASE = 0x2800;
            // Dot positions: 1,2,3,7 on left column, 4,5,6,8 on right column
        }

        /**
         * Graph axis configuration
         */
        struct AxisConfig
        {
            bool showLabels = true;
            bool showGrid = false;
            bool autoScale = true;
            uint64_t minValue = 0;
            uint64_t maxValue = 0;
            std::string unit = "B/s";
        };

        /**
         * Rendered graph output
         */
        struct RenderedGraph
        {
            std::vector<std::string> lines; // Each line of the graph
            uint64_t maxValue = 0;          // Actual max value in data
            uint64_t scaleMax = 0;          // Scale maximum used
            std::string scaleLabel;         // Human-readable scale label
        };

        /**
         * ASCII Graph Renderer
         * Converts bandwidth data to visual ASCII/Unicode graphs
         */
        class GraphRenderer
        {
        public:
            /**
             * Construct a graph renderer
             * @param width Width in characters
             * @param height Height in characters (excluding labels)
             */
            GraphRenderer(uint16_t width = 60, uint16_t height = 10);

            /**
             * Set graph dimensions
             */
            void setDimensions(uint16_t width, uint16_t height);

            /**
             * Get current dimensions
             */
            uint16_t getWidth() const { return m_width; }
            uint16_t getHeight() const { return m_height; }

            /**
             * Set graph style
             */
            void setStyle(GraphStyle style) { m_style = style; }
            GraphStyle getStyle() const { return m_style; }

            /**
             * Set whether to use Unicode characters (vs ASCII fallback)
             */
            void setUseUnicode(bool useUnicode) { m_useUnicode = useUnicode; }
            bool getUseUnicode() const { return m_useUnicode; }

            /**
             * Configure axis settings
             */
            void setAxisConfig(const AxisConfig &config) { m_axisConfig = config; }
            AxisConfig getAxisConfig() const { return m_axisConfig; }

            /**
             * Render a single-series bar graph
             * @param data Vector of values (newest last)
             * @param color Graph color
             * @return Rendered graph lines
             */
            RenderedGraph renderBars(const std::vector<uint64_t> &data, GraphColor color = GraphColor::Green) const;

            /**
             * Render a dual-series bar graph (e.g., upload/download)
             * @param data1 First series (shown on top/positive)
             * @param data2 Second series (shown on bottom/negative or different color)
             * @param color1 Color for first series
             * @param color2 Color for second series
             * @return Rendered graph lines
             */
            RenderedGraph renderDualBars(
                const std::vector<uint64_t> &data1,
                const std::vector<uint64_t> &data2,
                GraphColor color1 = GraphColor::Green,
                GraphColor color2 = GraphColor::Blue) const;

            /**
             * Render a sparkline (single-row mini graph)
             * @param data Vector of values
             * @return Single string representing the sparkline
             */
            std::string renderSparkline(const std::vector<uint64_t> &data) const;

            /**
             * Format a byte rate for display
             * @param bytesPerSecond Rate in bytes per second
             * @return Human-readable string (e.g., "1.5 MB/s")
             */
            static std::string formatRate(uint64_t bytesPerSecond);

            /**
             * Format bytes for display
             * @param bytes Byte count
             * @return Human-readable string (e.g., "1.5 GB")
             */
            static std::string formatBytes(uint64_t bytes);

            /**
             * Get ANSI color code for a graph color
             */
            static std::string getColorCode(GraphColor color);

            /**
             * Get ANSI reset code
             */
            static std::string getResetCode();

        private:
            uint16_t m_width;
            uint16_t m_height;
            GraphStyle m_style;
            bool m_useUnicode;
            AxisConfig m_axisConfig;

            /**
             * Get the appropriate block character for a value
             * @param value Normalized value 0.0-1.0
             * @return Block character string
             */
            std::string getBlockChar(double value) const;

            /**
             * Calculate nice scale for axis
             * @param maxValue Maximum data value
             * @return Nice round number for scale
             */
            uint64_t calculateNiceScale(uint64_t maxValue) const;

            /**
             * Generate Y-axis labels
             * @param scaleMax Scale maximum
             * @return Vector of label strings
             */
            std::vector<std::string> generateYLabels(uint64_t scaleMax) const;
        };

    } // namespace graph
} // namespace hindsight
