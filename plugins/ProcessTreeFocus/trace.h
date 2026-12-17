// Trace header for ProcessTreeFocus plugin
// This file is used by WPP_INIT_TRACING

#ifndef _TRACE_H
#define _TRACE_H

// No custom ETW events for this plugin - just need the macro to compile
#define WPP_CONTROL_GUIDS \
    WPP_DEFINE_CONTROL_GUID(ProcessTreeFocus, (12345678-1234-1234-1234-123456789012), \
        WPP_DEFINE_BIT(MYDRIVER_ALL_INFO) \
        )

#endif // _TRACE_H