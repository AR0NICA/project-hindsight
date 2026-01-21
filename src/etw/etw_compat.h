/**
 * Project Hindsight - ETW Compatibility Header for MinGW
 *
 * Provides ETW API declarations for MinGW which lacks the official
 * evntrace.h and evntcons.h headers from Windows SDK.
 *
 * References:
 * - Microsoft ETW documentation
 * - Windows SDK headers
 */

#ifndef HINDSIGHT_ETW_COMPAT_H
#define HINDSIGHT_ETW_COMPAT_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>

// ============================================================================
// Compiler compatibility macros
// ============================================================================

#ifndef EXTERN_C
#ifdef __cplusplus
#define EXTERN_C extern "C"
#else
#define EXTERN_C extern
#endif
#endif

#ifndef WMIAPI
#define WMIAPI WINAPI
#endif

// ============================================================================
// Windows Error Codes (if not defined)
// ============================================================================

#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS 0L
#endif

#ifndef ERROR_ACCESS_DENIED
#define ERROR_ACCESS_DENIED 5L
#endif

#ifndef ERROR_ALREADY_EXISTS
#define ERROR_ALREADY_EXISTS 183L
#endif

#ifndef ERROR_BAD_LENGTH
#define ERROR_BAD_LENGTH 24L
#endif

#ifndef ERROR_INVALID_PARAMETER
#define ERROR_INVALID_PARAMETER 87L
#endif

#ifndef ERROR_NO_SYSTEM_RESOURCES
#define ERROR_NO_SYSTEM_RESOURCES 1450L
#endif

#ifndef ERROR_WMI_INSTANCE_NOT_FOUND
#define ERROR_WMI_INSTANCE_NOT_FOUND 4201L
#endif

#ifndef ERROR_CANCELLED
#define ERROR_CANCELLED 1223L
#endif

// ============================================================================
// GUID comparison helper (if not defined)
// ============================================================================

#ifndef IsEqualGUID
#define IsEqualGUID(rguid1, rguid2) \
    (!memcmp(&(rguid1), &(rguid2), sizeof(GUID)))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    // ============================================================================
    // WNODE_HEADER from wmistr.h (not available in MinGW)
    // ============================================================================

    typedef struct _WNODE_HEADER
    {
        ULONG BufferSize;
        ULONG ProviderId;
        union
        {
            ULONG64 HistoricalContext;
            struct
            {
                ULONG Version;
                ULONG Linkage;
            };
        };
        union
        {
            ULONG CountLost;
            HANDLE KernelHandle;
            LARGE_INTEGER TimeStamp;
        };
        GUID Guid;
        ULONG ClientContext;
        ULONG Flags;
    } WNODE_HEADER, *PWNODE_HEADER;

    // ============================================================================
    // ETW_BUFFER_CONTEXT (must be defined before EVENT_TRACE)
    // ============================================================================

    typedef struct _ETW_BUFFER_CONTEXT
    {
        union
        {
            struct
            {
                UCHAR ProcessorNumber;
                UCHAR Alignment;
            };
            USHORT ProcessorIndex;
        };
        USHORT LoggerId;
    } ETW_BUFFER_CONTEXT, *PETW_BUFFER_CONTEXT;

    // ============================================================================
    // Type Definitions
    // ============================================================================

    typedef ULONG64 TRACEHANDLE, *PTRACEHANDLE;

#define INVALID_PROCESSTRACE_HANDLE ((TRACEHANDLE)INVALID_HANDLE_VALUE)

    // ============================================================================
    // Event Trace Flags
    // ============================================================================

#ifndef EVENT_TRACE_FLAG_NETWORK_TCPIP
#define EVENT_TRACE_FLAG_NETWORK_TCPIP 0x00010000
#endif

#ifndef EVENT_TRACE_FLAG_PROCESS
#define EVENT_TRACE_FLAG_PROCESS 0x00000001
#endif

    // ============================================================================
    // Log File Mode Constants
    // ============================================================================

#ifndef EVENT_TRACE_REAL_TIME_MODE
#define EVENT_TRACE_REAL_TIME_MODE 0x00000100
#endif

#ifndef EVENT_TRACE_SYSTEM_LOGGER_MODE
#define EVENT_TRACE_SYSTEM_LOGGER_MODE 0x02000000
#endif

#ifndef EVENT_TRACE_USE_PAGED_MEMORY
#define EVENT_TRACE_USE_PAGED_MEMORY 0x01000000
#endif

    // ============================================================================
    // Process Trace Mode Constants
    // ============================================================================

#ifndef PROCESS_TRACE_MODE_REAL_TIME
#define PROCESS_TRACE_MODE_REAL_TIME 0x00000100
#endif

#ifndef PROCESS_TRACE_MODE_EVENT_RECORD
#define PROCESS_TRACE_MODE_EVENT_RECORD 0x10000000
#endif

#ifndef PROCESS_TRACE_MODE_RAW_TIMESTAMP
#define PROCESS_TRACE_MODE_RAW_TIMESTAMP 0x00001000
#endif

    // ============================================================================
    // Control Codes
    // ============================================================================

#ifndef EVENT_TRACE_CONTROL_QUERY
#define EVENT_TRACE_CONTROL_QUERY 0
#endif

#ifndef EVENT_TRACE_CONTROL_STOP
#define EVENT_TRACE_CONTROL_STOP 1
#endif

#ifndef EVENT_TRACE_CONTROL_UPDATE
#define EVENT_TRACE_CONTROL_UPDATE 2
#endif

#ifndef EVENT_TRACE_CONTROL_FLUSH
#define EVENT_TRACE_CONTROL_FLUSH 3
#endif

    // ============================================================================
    // WNODE Flags
    // ============================================================================

#ifndef WNODE_FLAG_TRACED_GUID
#define WNODE_FLAG_TRACED_GUID 0x00020000
#endif

    // ============================================================================
    // Kernel Logger Name
    // ============================================================================

#ifndef KERNEL_LOGGER_NAMEW
#define KERNEL_LOGGER_NAMEW L"NT Kernel Logger"
#endif

#ifndef KERNEL_LOGGER_NAMEA
#define KERNEL_LOGGER_NAMEA "NT Kernel Logger"
#endif

    // ============================================================================
    // Structures
    // ============================================================================

    /**
     * EVENT_TRACE_PROPERTIES structure.
     * Used to configure and query trace sessions.
     */
    typedef struct _EVENT_TRACE_PROPERTIES
    {
        WNODE_HEADER Wnode;
        ULONG BufferSize;
        ULONG MinimumBuffers;
        ULONG MaximumBuffers;
        ULONG MaximumFileSize;
        ULONG LogFileMode;
        ULONG FlushTimer;
        ULONG EnableFlags;
        union
        {
            LONG AgeLimit;
            LONG FlushThreshold;
        };
        ULONG NumberOfBuffers;
        ULONG FreeBuffers;
        ULONG EventsLost;
        ULONG BuffersWritten;
        ULONG LogBuffersLost;
        ULONG RealTimeBuffersLost;
        HANDLE LoggerThreadId;
        ULONG LogFileNameOffset;
        ULONG LoggerNameOffset;
    } EVENT_TRACE_PROPERTIES, *PEVENT_TRACE_PROPERTIES;

    /**
     * EVENT_TRACE_HEADER structure.
     * Header for each event in a trace buffer.
     */
    typedef struct _EVENT_TRACE_HEADER
    {
        USHORT Size;
        union
        {
            USHORT FieldTypeFlags;
            struct
            {
                UCHAR HeaderType;
                UCHAR MarkerFlags;
            };
        };
        union
        {
            ULONG Version;
            struct
            {
                UCHAR Type;
                UCHAR Level;
                USHORT Version;
            } Class;
        };
        ULONG ThreadId;
        ULONG ProcessId;
        LARGE_INTEGER TimeStamp;
        union
        {
            GUID Guid;
            ULONGLONG GuidPtr;
        };
        union
        {
            struct
            {
                ULONG KernelTime;
                ULONG UserTime;
            };
            ULONG64 ProcessorTime;
            struct
            {
                ULONG ClientContext;
                ULONG Flags;
            };
        };
    } EVENT_TRACE_HEADER, *PEVENT_TRACE_HEADER;

    /**
     * EVENT_TRACE structure.
     * Represents a single event from the trace.
     */
    typedef struct _EVENT_TRACE
    {
        EVENT_TRACE_HEADER Header;
        ULONG InstanceId;
        ULONG ParentInstanceId;
        GUID ParentGuid;
        PVOID MofData;
        ULONG MofLength;
        union
        {
            ULONG ClientContext;
            ETW_BUFFER_CONTEXT BufferContext; // ETW_BUFFER_CONTEXT is now defined above
        };
    } EVENT_TRACE, *PEVENT_TRACE;

    /**
     * TRACE_LOGFILE_HEADER structure.
     * Header information for a trace log file.
     */
    typedef struct _TRACE_LOGFILE_HEADER
    {
        ULONG BufferSize;
        union
        {
            ULONG Version;
            struct
            {
                UCHAR MajorVersion;
                UCHAR MinorVersion;
                UCHAR SubVersion;
                UCHAR SubMinorVersion;
            } VersionDetail;
        };
        ULONG ProviderVersion;
        ULONG NumberOfProcessors;
        LARGE_INTEGER EndTime;
        ULONG TimerResolution;
        ULONG MaximumFileSize;
        ULONG LogFileMode;
        ULONG BuffersWritten;
        union
        {
            GUID LogInstanceGuid;
            struct
            {
                ULONG StartBuffers;
                ULONG PointerSize;
                ULONG EventsLost;
                ULONG CpuSpeedInMHz;
            };
        };
        LPWSTR LoggerName;
        LPWSTR LogFileName;
        TIME_ZONE_INFORMATION TimeZone;
        LARGE_INTEGER BootTime;
        LARGE_INTEGER PerfFreq;
        LARGE_INTEGER StartTime;
        ULONG ReservedFlags;
        ULONG BuffersLost;
    } TRACE_LOGFILE_HEADER, *PTRACE_LOGFILE_HEADER;

    // Forward declarations for callback types
    typedef struct _EVENT_TRACE_LOGFILEW EVENT_TRACE_LOGFILEW, *PEVENT_TRACE_LOGFILEW;

    /**
     * Callback function types.
     */
    typedef VOID(WINAPI *PEVENT_CALLBACK)(PEVENT_TRACE pEvent);
    typedef ULONG(WINAPI *PEVENT_TRACE_BUFFER_CALLBACKW)(PEVENT_TRACE_LOGFILEW Logfile);

    /**
     * EVENT_RECORD structure (Vista+).
     * Modern event structure with extended information.
     */
    typedef struct _EVENT_DESCRIPTOR
    {
        USHORT Id;
        UCHAR Version;
        UCHAR Channel;
        UCHAR Level;
        UCHAR Opcode;
        USHORT Task;
        ULONGLONG Keyword;
    } EVENT_DESCRIPTOR, *PEVENT_DESCRIPTOR;

    typedef struct _EVENT_HEADER
    {
        USHORT Size;
        USHORT HeaderType;
        USHORT Flags;
        USHORT EventProperty;
        ULONG ThreadId;
        ULONG ProcessId;
        LARGE_INTEGER TimeStamp;
        GUID ProviderId;
        EVENT_DESCRIPTOR EventDescriptor;
        union
        {
            struct
            {
                ULONG KernelTime;
                ULONG UserTime;
            };
            ULONG64 ProcessorTime;
        };
        GUID ActivityId;
    } EVENT_HEADER, *PEVENT_HEADER;

    // Note: ETW_BUFFER_CONTEXT is defined earlier in this file

    typedef struct _EVENT_HEADER_EXTENDED_DATA_ITEM
    {
        USHORT Reserved1;
        USHORT ExtType;
        struct
        {
            USHORT Linkage : 1;
            USHORT Reserved2 : 15;
        };
        USHORT DataSize;
        ULONGLONG DataPtr;
    } EVENT_HEADER_EXTENDED_DATA_ITEM, *PEVENT_HEADER_EXTENDED_DATA_ITEM;

    typedef struct _EVENT_RECORD
    {
        EVENT_HEADER EventHeader;
        ETW_BUFFER_CONTEXT BufferContext;
        USHORT ExtendedDataCount;
        USHORT UserDataLength;
        PEVENT_HEADER_EXTENDED_DATA_ITEM ExtendedData;
        PVOID UserData;
        PVOID UserContext;
    } EVENT_RECORD, *PEVENT_RECORD;

    typedef VOID(WINAPI *PEVENT_RECORD_CALLBACK)(PEVENT_RECORD EventRecord);

    /**
     * EVENT_TRACE_LOGFILEW structure.
     * Used to open and configure a trace for consumption.
     */
    typedef struct _EVENT_TRACE_LOGFILEW
    {
        LPWSTR LogFileName;
        LPWSTR LoggerName;
        LONGLONG CurrentTime;
        ULONG BuffersRead;
        union
        {
            ULONG LogFileMode;
            ULONG ProcessTraceMode;
        };
        EVENT_TRACE CurrentEvent;
        TRACE_LOGFILE_HEADER LogfileHeader;
        PEVENT_TRACE_BUFFER_CALLBACKW BufferCallback;
        ULONG BufferSize;
        ULONG Filled;
        ULONG EventsLost;
        union
        {
            PEVENT_CALLBACK EventCallback;
            PEVENT_RECORD_CALLBACK EventRecordCallback;
        };
        ULONG IsKernelTrace;
        PVOID Context;
    } EVENT_TRACE_LOGFILEW, *PEVENT_TRACE_LOGFILEW;

    // ============================================================================
    // Function Declarations
    // ============================================================================

    EXTERN_C ULONG WMIAPI StartTraceW(
        PTRACEHANDLE TraceHandle,
        LPCWSTR InstanceName,
        PEVENT_TRACE_PROPERTIES Properties);

    EXTERN_C ULONG WMIAPI ControlTraceW(
        TRACEHANDLE TraceHandle,
        LPCWSTR InstanceName,
        PEVENT_TRACE_PROPERTIES Properties,
        ULONG ControlCode);

    EXTERN_C ULONG WMIAPI StopTraceW(
        TRACEHANDLE TraceHandle,
        LPCWSTR InstanceName,
        PEVENT_TRACE_PROPERTIES Properties);

    EXTERN_C TRACEHANDLE WMIAPI OpenTraceW(
        PEVENT_TRACE_LOGFILEW Logfile);

    EXTERN_C ULONG WMIAPI ProcessTrace(
        PTRACEHANDLE HandleArray,
        ULONG HandleCount,
        LPFILETIME StartTime,
        LPFILETIME EndTime);

    EXTERN_C ULONG WMIAPI CloseTrace(
        TRACEHANDLE TraceHandle);

#ifdef __cplusplus
}
#endif

#endif // HINDSIGHT_ETW_COMPAT_H
