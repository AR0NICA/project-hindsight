<div align="center">

# Project Hindsight

**Real-time Windows Network Traffic Monitor**

[![Windows](https://img.shields.io/badge/Platform-Windows%2010+-0078D6?style=for-the-badge&logo=windows&logoColor=white)](https://www.microsoft.com/windows)
[![C++17](https://img.shields.io/badge/C++-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![License](https://img.shields.io/badge/License-MIT-green?style=for-the-badge)](LICENSE)

*Per-process bandwidth tracking with terminal UI*

---

</div>

## Features

| Feature | Description |
|---------|-------------|
| **Real-time Monitoring** | Live network traffic tracking using ETW (Event Tracing for Windows) |
| **Per-process Tracking** | Individual download/upload rates for each process |
| **Visual Graphs** | ASCII/Unicode bandwidth sparklines and charts |
| **Protocol Support** | TCP and UDP traffic over IPv4 and IPv6 |
| **Smart Filtering** | Filter by process name (regex) or PID |
| **Export Options** | CSV and JSON logs with automatic file rotation |
| **UI** | ANSI color terminal interface |

---

## Requirements

| Requirement | Details |
|-------------|---------|
| **OS** | Windows 10 or later |
| **Privileges** | Administrator (required for ETW) |
| **Compiler** | MinGW g++ 6.3.0+ |

---

## Building

```bash
g++ -std=c++17 -Wall -I. -o build/hindsight.exe \
    main.cpp src/app.cpp src/ui/terminal.cpp \
    src/etw/events.cpp src/etw/session.cpp \
    src/network/udp_session.cpp src/network/process_mapper.cpp \
    src/filter/filter.cpp src/graph/graph.cpp src/log/log_export.cpp \
    -lws2_32 -ladvapi32 -liphlpapi -lpsapi
```

---

## Usage

```
hindsight [options]
```

### Options

| Option | Description |
|--------|-------------|
| `-h, --help` | Show help message |
| `-l, --log [path]` | Enable logging to file (default: current directory) |
| `-f, --format <fmt>` | Log format: `csv` (default) or `json` |
| `-p, --pid <pid>` | Filter by process ID |
| `-n, --name <pattern>` | Filter by process name (regex pattern) |
| `-r, --refresh <ms>` | Refresh rate in milliseconds (default: 1000) |
| `--no-unicode` | Use ASCII characters only |
| `--no-graph` | Disable bandwidth graph display |

### Examples

```bash
# Start monitoring all traffic
hindsight

# Log to 'logs' directory in JSON format
hindsight -l logs -f json

# Monitor only Chrome processes
hindsight -n "chrome.*"

# Monitor only process with PID 1234
hindsight -p 1234
```

---

## Keyboard Controls

| Key | Action |
|:---:|--------|
| <kbd>1</kbd> | Overview (dashboard) |
| <kbd>2</kbd> | Process list |
| <kbd>H</kbd> | Help screen |
| <kbd>Space</kbd> | Pause/Resume monitoring |
| <kbd>C</kbd> | Clear all statistics |
| <kbd>F</kbd> | Flush log file |
| <kbd>Q</kbd> / <kbd>ESC</kbd> | Quit |

---

## Test Results

<table>
<tr>
<td>

| Module | Status |
|--------|:------:|
| Terminal UI | ✅ 7 |
| Ring Buffer | ✅ 9 |
| ETW Events | ✅ 6 |
| ETW Session | ✅ 5 |
| UDP Session | ✅ 9 |

</td>
<td>

| Module | Status |
|--------|:------:|
| Process Mapper | ✅ 9 |
| Filter Engine | ✅ 19 |
| Graph Renderer | ✅ 21 |
| Log Export | ✅ 16 |
| **Total** | **101** |

</td>
</tr>
</table>

---

## Technical Details

<details>
<summary><b>ETW (Event Tracing for Windows)</b></summary>

Uses NT Kernel Logger for TCP/IP events with high precision timestamps. Provides low-overhead system-wide network event capture.

</details>

<details>
<summary><b>Threading Model</b></summary>

Windows native threads (`CreateThread`) with `CRITICAL_SECTION` for synchronization. Lock-free ring buffers for event passing.

</details>

<details>
<summary><b>MinGW Compatibility</b></summary>

Custom ETW headers and dynamic function loading for IP Helper API. Works with standard MinGW-w64 toolchain.

</details>

<details>
<summary><b>Terminal Rendering</b></summary>

ANSI/VT100 escape sequences with `ENABLE_VIRTUAL_TERMINAL_PROCESSING`. Unicode block characters (U+2581-U+2588) with ASCII fallback.

</details>

---

## License

This project is licensed under the **MIT License** - see the [LICENSE](LICENSE) file for details.

---