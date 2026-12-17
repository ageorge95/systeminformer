/*
 * Copyright (c) 2024 System Informer Contributors
 *
 * This file is part of System Informer.
 *
 * Focus on a process subtree - show only a process and its descendants.
 */

#include "ptfocus.h"

PPH_PLUGIN PluginInstance;

PH_CALLBACK_REGISTRATION PluginLoadCallbackRegistration;
PH_CALLBACK_REGISTRATION PluginUnloadCallbackRegistration;
PH_CALLBACK_REGISTRATION PluginMenuItemCallbackRegistration;
PH_CALLBACK_REGISTRATION ProcessMenuInitializingCallbackRegistration;
PH_CALLBACK_REGISTRATION ProcessItemsUpdatedCallbackRegistration;

PTF_FOCUS_STATE FocusState = { 0 };

/**
 * Builds the list of descendant PIDs for the currently focused process.
 * Walks all process nodes and collects those that are descendants of the focus.
 */
VOID PtfBuildDescendantSet(VOID)
{
    if (!FocusState.IsActive || !FocusState.FocusProcessId)
        return;

    // Clear existing list
    if (FocusState.DescendantPids)
    {
        PhClearList(FocusState.DescendantPids);
    }
    else
    {
        FocusState.DescendantPids = PhCreateList(256);
    }

    // Walk all process nodes to find descendants
    PPH_TN_FILTER_SUPPORT filterSupport = PhGetFilterSupportProcessTreeList();
    if (!filterSupport || !filterSupport->NodeList)
        return;

    // Start with the focus PID
    PhAddItemList(FocusState.DescendantPids, FocusState.FocusProcessId);

    // Walk all nodes and check if they're descendants
    for (ULONG i = 0; i < filterSupport->NodeList->Count; i++)
    {
        PPH_PROCESS_NODE node = (PPH_PROCESS_NODE)filterSupport->NodeList->Items[i];
        if (!node)
            continue;

        // Check if this node is a descendant of our focus
        PPH_PROCESS_NODE current = node;
        while (current->Parent)
        {
            if (current->Parent->ProcessId == FocusState.FocusProcessId)
            {
                PhAddItemList(FocusState.DescendantPids, node->ProcessId);
                break;
            }
            current = current->Parent;
        }
    }
}

/**
 * Checks if a given PID is in the descendant list (including the focus itself).
 */
BOOLEAN PtfIsDescendantOfFocus(
    _In_ HANDLE ProcessId
)
{
    if (!FocusState.IsActive || !FocusState.DescendantPids)
        return FALSE;

    // Handle 0 PID (System Idle Process)
    if (ProcessId == SYSTEM_IDLE_PROCESS_ID)
        return FALSE;

    // Check if the PID is in our descendant list
    for (ULONG i = 0; i < FocusState.DescendantPids->Count; i++)
    {
        if (FocusState.DescendantPids->Items[i] == ProcessId)
            return TRUE;
    }
    return FALSE;
}

/**
 * Filter callback - returns TRUE if node should be visible.
 * A node is visible if it's the focus process or a descendant.
 */
BOOLEAN NTAPI PtfFocusFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
)
{
    if (!FocusState.IsActive)
        return TRUE; // No focus active, show everything

    PPH_PROCESS_NODE processNode = (PPH_PROCESS_NODE)Node;
    if (!processNode)
        return TRUE;

    return PtfIsDescendantOfFocus(processNode->ProcessId);
}

/**
 * Updates the focus state when a process is selected for focus.
 * Captures the focus process ID and rebuilds the descendant set.
 */
VOID PtfUpdateFocusState(
    _In_ PPH_PROCESS_ITEM ProcessItem
)
{
    if (!ProcessItem)
        return;

    // Clear any existing focus
    PtfClearFocusState();

    FocusState.FocusProcessId = ProcessItem->ProcessId;
    FocusState.IsActive = TRUE;

    // Build the descendant set
    PtfBuildDescendantSet();

    // Apply the filter
    PPH_TN_FILTER_SUPPORT filterSupport = PhGetFilterSupportProcessTreeList();
    if (filterSupport)
    {
        FocusState.FilterEntry = PhAddTreeNewFilter(filterSupport, PtfFocusFilterCallback, NULL);

        // Expand all nodes so descendants are traversed
        PhExpandAllProcessNodes(TRUE);

        // Apply filters to update visibility
        PhApplyTreeNewFilters(filterSupport);
    }
}

/**
 * Clears the focus state and removes the filter.
 */
VOID PtfClearFocusState(VOID)
{
    if (!FocusState.IsActive)
        return;

    FocusState.IsActive = FALSE;
    FocusState.FocusProcessId = NULL;

    PPH_TN_FILTER_SUPPORT filterSupport = PhGetFilterSupportProcessTreeList();
    if (filterSupport && FocusState.FilterEntry)
    {
        PhRemoveTreeNewFilter(filterSupport, FocusState.FilterEntry);
        FocusState.FilterEntry = NULL;

        // Re-apply filters to show all processes again
        PhApplyTreeNewFilters(filterSupport);
    }

    if (FocusState.DescendantPids)
    {
        PhDereferenceObject(FocusState.DescendantPids);
        FocusState.DescendantPids = NULL;
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfLoadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
)
{
    WPP_INIT_TRACING(PLUGIN_NAME);
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfUnloadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
)
{
    PtfClearFocusState();
    WPP_CLEANUP();
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfProcessItemsUpdatedCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
)
{
    // Rebuild descendant set when process list changes
    if (FocusState.IsActive)
    {
        PtfBuildDescendantSet();
        PPH_TN_FILTER_SUPPORT filterSupport = PhGetFilterSupportProcessTreeList();
        if (filterSupport)
        {
            PhApplyTreeNewFilters(filterSupport);
        }
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfProcessMenuInitializingCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
)
{
    PPH_PLUGIN_MENU_INFORMATION menuInfo = Parameter;
    PPH_PROCESS_ITEM processItem = NULL;
    PPH_EMENU_ITEM miscMenu;
    PPH_EMENU_ITEM menuItem;
    ULONG flags = 0;

    if (menuInfo->u.Process.NumberOfProcesses == 1)
    {
        processItem = menuInfo->u.Process.Processes[0];
    }
    else
    {
        flags = PH_EMENU_DISABLED;
    }

    if (processItem)
    {
        if (PH_IS_FAKE_PROCESS_ID(processItem->ProcessId) ||
            processItem->ProcessId == SYSTEM_IDLE_PROCESS_ID)
        {
            flags = PH_EMENU_DISABLED;
        }
    }
    else
    {
        flags = PH_EMENU_DISABLED;
    }

    miscMenu = PhFindEMenuItem(menuInfo->Menu, 0, NULL, PHAPP_ID_PROCESS_MISCELLANEOUS);

    if (miscMenu)
    {
        if (!FocusState.IsActive)
        {
            menuItem = PhPluginCreateEMenuItem(
                PluginInstance,
                flags,
                ID_PROCESS_FOCUS_SUBTREE,
                L"Focus on this &subtree",
                processItem
            );
            PhInsertEMenuItem(miscMenu, menuItem, ULONG_MAX);
        }
        else
        {
            menuItem = PhPluginCreateEMenuItem(
                PluginInstance,
                flags,
                ID_PROCESS_CLEAR_FOCUS_SUBTREE,
                L"&Clear subtree focus",
                NULL
            );
            PhInsertEMenuItem(miscMenu, menuItem, ULONG_MAX);
        }
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfMenuItemCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
)
{
    PPH_PLUGIN_MENU_ITEM menuItem = Parameter;

    switch (menuItem->Id)
    {
    case ID_PROCESS_FOCUS_SUBTREE:
        {
            PPH_PROCESS_ITEM processItem = (PPH_PROCESS_ITEM)menuItem->Context;
            if (processItem)
            {
                PtfUpdateFocusState(processItem);
            }
        }
        break;
    case ID_PROCESS_CLEAR_FOCUS_SUBTREE:
        {
            PtfClearFocusState();
        }
        break;
    }
}

VOID PtfInitializePlugin(
    _In_ PPH_PLUGIN PluginInstance
)
{
    PluginInstance = PluginInstance;

    PhRegisterCallback(
        PhGetPluginCallback(PluginInstance, PluginCallbackLoad),
        PtfLoadCallback,
        NULL,
        &PluginLoadCallbackRegistration
    );

    PhRegisterCallback(
        PhGetPluginCallback(PluginInstance, PluginCallbackUnload),
        PtfUnloadCallback,
        NULL,
        &PluginUnloadCallbackRegistration
    );

    PhRegisterCallback(
        PhGetPluginCallback(PluginInstance, PluginCallbackMenuItem),
        PtfMenuItemCallback,
        NULL,
        &PluginMenuItemCallbackRegistration
    );

    PhRegisterCallback(
        PhGetGeneralCallback(GeneralCallbackProcessMenuInitializing),
        PtfProcessMenuInitializingCallback,
        NULL,
        &ProcessMenuInitializingCallbackRegistration
    );

    PhRegisterCallback(
        PhGetGeneralCallback(GeneralCallbackProcessesUpdated),
        PtfProcessItemsUpdatedCallback,
        NULL,
        &ProcessItemsUpdatedCallbackRegistration
    );

    // Reserve command IDs
    PhPluginReserveIds(2);
}