/**
 * Project Hindsight - ASCII Graph Renderer Implementation
 */

#include "graph.h"

#include <sstream>
#include <iomanip>
#include <cmath>

namespace hindsight
{
    namespace graph
    {

        // ============================================================================
        // GraphRenderer Implementation
        // ============================================================================

        GraphRenderer::GraphRenderer(uint16_t width, uint16_t height)
            : m_width(width), m_height(height), m_style(GraphStyle::Bars), m_useUnicode(true)
        {
        }

        void GraphRenderer::setDimensions(uint16_t width, uint16_t height)
        {
            m_width = width;
            m_height = height;
        }

        std::string GraphRenderer::getBlockChar(double value) const
        {
            if (value <= 0.0)
            {
                return m_useUnicode ? blocks::EMPTY : blocks::ASCII_EMPTY;
            }

            if (!m_useUnicode)
            {
                // ASCII fallback
                if (value < 0.25)
                    return blocks::ASCII_LOW;
                if (value < 0.5)
                    return blocks::ASCII_MED;
                if (value < 0.75)
                    return blocks::ASCII_HIGH;
                return blocks::ASCII_FULL;
            }

            // Unicode block selection (8 levels)
            if (value < 0.125)
                return blocks::BLOCK_1;
            if (value < 0.25)
                return blocks::BLOCK_2;
            if (value < 0.375)
                return blocks::BLOCK_3;
            if (value < 0.5)
                return blocks::BLOCK_4;
            if (value < 0.625)
                return blocks::BLOCK_5;
            if (value < 0.75)
                return blocks::BLOCK_6;
            if (value < 0.875)
                return blocks::BLOCK_7;
            return blocks::FULL;
        }

        uint64_t GraphRenderer::calculateNiceScale(uint64_t maxValue) const
        {
            if (maxValue == 0)
                return 1024; // 1 KB/s minimum

            // Find the magnitude
            double magnitude = std::pow(10.0, std::floor(std::log10(static_cast<double>(maxValue))));
            double normalized = maxValue / magnitude;

            // Round up to nice number
            double nice;
            if (normalized <= 1.0)
                nice = 1.0;
            else if (normalized <= 2.0)
                nice = 2.0;
            else if (normalized <= 5.0)
                nice = 5.0;
            else
                nice = 10.0;

            uint64_t result = static_cast<uint64_t>(nice * magnitude);

            // Ensure result is at least maxValue
            if (result < maxValue)
            {
                result = static_cast<uint64_t>(std::ceil(static_cast<double>(maxValue) / magnitude) * magnitude);
            }

            return result;
        }

        std::vector<std::string> GraphRenderer::generateYLabels(uint64_t scaleMax) const
        {
            std::vector<std::string> labels;

            for (int i = m_height; i >= 0; --i)
            {
                uint64_t value = (scaleMax * i) / m_height;
                labels.push_back(formatRate(value));
            }

            return labels;
        }

        RenderedGraph GraphRenderer::renderBars(const std::vector<uint64_t> &data, GraphColor color) const
        {
            RenderedGraph result;

            if (data.empty())
            {
                for (uint16_t i = 0; i < m_height; ++i)
                {
                    result.lines.push_back(std::string(m_width, ' '));
                }
                return result;
            }

            // Find max value
            result.maxValue = 0;
            for (uint64_t v : data)
            {
                if (v > result.maxValue)
                    result.maxValue = v;
            }

            // Calculate scale
            if (m_axisConfig.autoScale)
            {
                result.scaleMax = calculateNiceScale(result.maxValue);
            }
            else
            {
                result.scaleMax = m_axisConfig.maxValue > 0 ? m_axisConfig.maxValue : result.maxValue;
            }

            if (result.scaleMax == 0)
                result.scaleMax = 1;

            result.scaleLabel = formatRate(result.scaleMax);

            // Determine how many data points to show
            size_t dataPoints = std::min(static_cast<size_t>(m_width), data.size());
            size_t startIdx = data.size() > m_width ? data.size() - m_width : 0;

            // Get color codes
            std::string colorCode = getColorCode(color);
            std::string resetCode = getResetCode();

            // Render each row (top to bottom)
            for (uint16_t row = 0; row < m_height; ++row)
            {
                std::ostringstream line;
                double rowThreshold = 1.0 - (static_cast<double>(row) / m_height);
                double rowThresholdNext = 1.0 - (static_cast<double>(row + 1) / m_height);

                // Pad left if data is smaller than width
                size_t padding = m_width > dataPoints ? m_width - dataPoints : 0;
                for (size_t i = 0; i < padding; ++i)
                {
                    line << " ";
                }

                // Render each column
                for (size_t i = 0; i < dataPoints; ++i)
                {
                    double normalized = static_cast<double>(data[startIdx + i]) / result.scaleMax;

                    if (normalized >= rowThreshold)
                    {
                        // Full block for this row
                        line << colorCode << (m_useUnicode ? blocks::FULL : blocks::ASCII_FULL) << resetCode;
                    }
                    else if (normalized > rowThresholdNext)
                    {
                        // Partial block
                        double partialValue = (normalized - rowThresholdNext) / (rowThreshold - rowThresholdNext);
                        line << colorCode << getBlockChar(partialValue) << resetCode;
                    }
                    else
                    {
                        line << " ";
                    }
                }

                result.lines.push_back(line.str());
            }

            return result;
        }

        RenderedGraph GraphRenderer::renderDualBars(
            const std::vector<uint64_t> &data1,
            const std::vector<uint64_t> &data2,
            GraphColor color1,
            GraphColor color2) const
        {
            RenderedGraph result;

            // Find max value across both series
            result.maxValue = 0;
            for (uint64_t v : data1)
            {
                if (v > result.maxValue)
                    result.maxValue = v;
            }
            for (uint64_t v : data2)
            {
                if (v > result.maxValue)
                    result.maxValue = v;
            }

            // Calculate scale
            if (m_axisConfig.autoScale)
            {
                result.scaleMax = calculateNiceScale(result.maxValue);
            }
            else
            {
                result.scaleMax = m_axisConfig.maxValue > 0 ? m_axisConfig.maxValue : result.maxValue;
            }

            if (result.scaleMax == 0)
                result.scaleMax = 1;

            result.scaleLabel = formatRate(result.scaleMax);

            // Split height between two series
            uint16_t halfHeight = m_height / 2;

            // Determine how many data points to show
            size_t maxDataSize = std::max(data1.size(), data2.size());
            size_t dataPoints = std::min(static_cast<size_t>(m_width), maxDataSize);
            size_t startIdx1 = data1.size() > m_width ? data1.size() - m_width : 0;
            size_t startIdx2 = data2.size() > m_width ? data2.size() - m_width : 0;

            std::string colorCode1 = getColorCode(color1);
            std::string colorCode2 = getColorCode(color2);
            std::string resetCode = getResetCode();

            // Render top half (data1)
            for (uint16_t row = 0; row < halfHeight; ++row)
            {
                std::ostringstream line;
                double rowThreshold = 1.0 - (static_cast<double>(row) / halfHeight);
                double rowThresholdNext = 1.0 - (static_cast<double>(row + 1) / halfHeight);

                size_t padding = m_width > dataPoints ? m_width - dataPoints : 0;
                for (size_t i = 0; i < padding; ++i)
                {
                    line << " ";
                }

                for (size_t i = 0; i < dataPoints; ++i)
                {
                    uint64_t value = 0;
                    if (i + startIdx1 < data1.size())
                    {
                        size_t idx = data1.size() - dataPoints + i;
                        if (idx < data1.size())
                            value = data1[idx];
                    }

                    double normalized = static_cast<double>(value) / result.scaleMax;

                    if (normalized >= rowThreshold)
                    {
                        line << colorCode1 << (m_useUnicode ? blocks::FULL : blocks::ASCII_FULL) << resetCode;
                    }
                    else if (normalized > rowThresholdNext)
                    {
                        double partialValue = (normalized - rowThresholdNext) / (rowThreshold - rowThresholdNext);
                        line << colorCode1 << getBlockChar(partialValue) << resetCode;
                    }
                    else
                    {
                        line << " ";
                    }
                }

                result.lines.push_back(line.str());
            }

            // Render bottom half (data2) - mirrored
            for (uint16_t row = 0; row < halfHeight; ++row)
            {
                std::ostringstream line;
                double rowThreshold = static_cast<double>(row + 1) / halfHeight;
                double rowThresholdPrev = static_cast<double>(row) / halfHeight;

                size_t padding = m_width > dataPoints ? m_width - dataPoints : 0;
                for (size_t i = 0; i < padding; ++i)
                {
                    line << " ";
                }

                for (size_t i = 0; i < dataPoints; ++i)
                {
                    uint64_t value = 0;
                    if (i + startIdx2 < data2.size())
                    {
                        size_t idx = data2.size() - dataPoints + i;
                        if (idx < data2.size())
                            value = data2[idx];
                    }

                    double normalized = static_cast<double>(value) / result.scaleMax;

                    if (normalized >= rowThreshold)
                    {
                        line << colorCode2 << (m_useUnicode ? blocks::FULL : blocks::ASCII_FULL) << resetCode;
                    }
                    else if (normalized > rowThresholdPrev)
                    {
                        double partialValue = (normalized - rowThresholdPrev) / (rowThreshold - rowThresholdPrev);
                        // Use upper blocks for mirrored effect
                        line << colorCode2 << getBlockChar(partialValue) << resetCode;
                    }
                    else
                    {
                        line << " ";
                    }
                }

                result.lines.push_back(line.str());
            }

            return result;
        }

        std::string GraphRenderer::renderSparkline(const std::vector<uint64_t> &data) const
        {
            if (data.empty())
            {
                return std::string(m_width, ' ');
            }

            // Find max value
            uint64_t maxValue = 0;
            for (uint64_t v : data)
            {
                if (v > maxValue)
                    maxValue = v;
            }

            if (maxValue == 0)
                maxValue = 1;

            // Determine how many data points to show
            size_t dataPoints = std::min(static_cast<size_t>(m_width), data.size());
            size_t startIdx = data.size() > m_width ? data.size() - m_width : 0;

            std::ostringstream result;

            // Pad left
            size_t padding = m_width > dataPoints ? m_width - dataPoints : 0;
            for (size_t i = 0; i < padding; ++i)
            {
                result << " ";
            }

            // Render sparkline using block characters
            for (size_t i = 0; i < dataPoints; ++i)
            {
                double normalized = static_cast<double>(data[startIdx + i]) / maxValue;
                result << getBlockChar(normalized);
            }

            return result.str();
        }

        std::string GraphRenderer::formatRate(uint64_t bytesPerSecond)
        {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(1);

            if (bytesPerSecond >= 1024ULL * 1024ULL * 1024ULL)
            {
                oss << (static_cast<double>(bytesPerSecond) / (1024.0 * 1024.0 * 1024.0)) << " GB/s";
            }
            else if (bytesPerSecond >= 1024ULL * 1024ULL)
            {
                oss << (static_cast<double>(bytesPerSecond) / (1024.0 * 1024.0)) << " MB/s";
            }
            else if (bytesPerSecond >= 1024ULL)
            {
                oss << (static_cast<double>(bytesPerSecond) / 1024.0) << " KB/s";
            }
            else
            {
                oss << bytesPerSecond << " B/s";
            }

            return oss.str();
        }

        std::string GraphRenderer::formatBytes(uint64_t bytes)
        {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(1);

            if (bytes >= 1024ULL * 1024ULL * 1024ULL * 1024ULL)
            {
                oss << (static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0 * 1024.0)) << " TB";
            }
            else if (bytes >= 1024ULL * 1024ULL * 1024ULL)
            {
                oss << (static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0)) << " GB";
            }
            else if (bytes >= 1024ULL * 1024ULL)
            {
                oss << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MB";
            }
            else if (bytes >= 1024ULL)
            {
                oss << (static_cast<double>(bytes) / 1024.0) << " KB";
            }
            else
            {
                oss << bytes << " B";
            }

            return oss.str();
        }

        std::string GraphRenderer::getColorCode(GraphColor color)
        {
            switch (color)
            {
            case GraphColor::Green:
                return "\x1b[32m";
            case GraphColor::Blue:
                return "\x1b[34m";
            case GraphColor::Cyan:
                return "\x1b[36m";
            case GraphColor::Yellow:
                return "\x1b[33m";
            case GraphColor::Red:
                return "\x1b[31m";
            case GraphColor::White:
                return "\x1b[37m";
            default:
                return "";
            }
        }

        std::string GraphRenderer::getResetCode()
        {
            return "\x1b[0m";
        }

    } // namespace graph
} // namespace hindsight
