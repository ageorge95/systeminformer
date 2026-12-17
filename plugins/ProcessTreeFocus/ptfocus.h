/*
 * Copyright (c) 2024 System Informer Contributors
 *
 * This file is part of System Informer.
 *
 * Focus on a process subtree - show only a process and its descendants.
 */

#ifndef _PTFOCUS_H
#define _PTFOCUS_H

#include <phdk.h>
#include <phappresource.h>

#include "resource.h"

#include <trace.h>

#define PLUGIN_NAME L"ProcessTreeFocus"

// Plugin-local menu command IDs
#define ID_PROCESS_FOCUS_SUBTREE 1000
#define ID_PROCESS_CLEAR_FOCUS_SUBTREE 1001

// Focus state structure
typedef struct _PTF_FOCUS_STATE
{
    HANDLE FocusProcessId;
    PPH_TN_FILTER_ENTRY FilterEntry;
    BOOLEAN IsActive;
} PTF_FOCUS_STATE, *PPTF_FOCUS_STATE;

// Global focus state
extern PTF_FOCUS_STATE FocusState;

VOID PtfUpdateFocusState(
    _In_ HANDLE ProcessId
    );

VOID PtfClearFocusState(
    _In_ BOOLEAN ApplyFilters
    );

#endif
