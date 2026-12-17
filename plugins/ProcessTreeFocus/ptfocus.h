/*
 * Copyright (c) 2024 System Informer Contributors
 *
 * This file is part of System Informer.
 *
 * Focus on a process subtree - show only a process and its descendants.
 */

#ifndef _PTFOCUS_H
#define _PTFOCUS_H

#define PHNT_VERSION PHNT_WINDOWS_NEW

#include <phdk.h>
#include <phappres.h>

#include "resource.h"

#include <trace.h>

#define PLUGIN_NAME L"ProcessTreeFocus"

// Command IDs (reserved via PhPluginReserveIds)
#define ID_PROCESS_FOCUS_SUBTREE 1000
#define ID_PROCESS_CLEAR_FOCUS_SUBTREE 1001

// PHAPP_ID_PROCESS_MISCELLANEOUS is not in the SDK, use approximate value
#ifndef PHAPP_ID_PROCESS_MISCELLANEOUS
#define PHAPP_ID_PROCESS_MISCELLANEOUS 40000
#endif

// Use PPH_LIST for descendant tracking (simpler than hash set)
// PPH_LIST is a dynamic array from phlib

PHAPPAPI VOID NTAPI PhDereferenceObject(
    _In_ PVOID Object
);

// Focus state structure
typedef struct _PTF_FOCUS_STATE
{
    HANDLE FocusProcessId;
    PPH_LIST DescendantPids;
    PPH_TN_FILTER_ENTRY FilterEntry;
    BOOLEAN IsActive;
} PTF_FOCUS_STATE, *PPTF_FOCUS_STATE;

// Global focus state
extern PTF_FOCUS_STATE FocusState;

// Function declarations
VOID PtfInitializePlugin(
    _In_ PPH_PLUGIN PluginInstance
);

VOID PtfLoadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
);

VOID PtfUnloadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
);

VOID PtfProcessMenuInitializingCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
);

VOID PtfMenuItemCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
);

VOID PtfProcessItemsUpdatedCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
);

BOOLEAN NTAPI PtfFocusFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
);

VOID PtfUpdateFocusState(
    _In_ PPH_PROCESS_ITEM ProcessItem
);

VOID PtfClearFocusState(
    VOID
);

BOOLEAN PtfIsDescendantOfFocus(
    _In_ HANDLE ProcessId
);

VOID PtfBuildDescendantSet(
    VOID
);

#endif