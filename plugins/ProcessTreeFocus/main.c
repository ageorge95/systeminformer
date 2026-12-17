/*
 * Copyright (c) 2024 System Informer Contributors
 *
 * This file is part of System Informer.
 *
 * Focus on a process subtree - show only a process and its descendants.
 */

#include "ptfocus.h"

PPH_PLUGIN PluginInstance;

PH_CALLBACK_REGISTRATION PluginUnloadCallbackRegistration;
PH_CALLBACK_REGISTRATION PluginMenuItemCallbackRegistration;
PH_CALLBACK_REGISTRATION MainMenuInitializingCallbackRegistration;
PH_CALLBACK_REGISTRATION ProcessMenuInitializingCallbackRegistration;
PH_CALLBACK_REGISTRATION ProcessItemsUpdatedCallbackRegistration;

PTF_FOCUS_STATE FocusState = { 0 };

/**
 * Filter callback - returns TRUE if node should be visible.
 * A node is visible if it's the focus process or one of its descendants.
 */
_Function_class_(PH_TN_FILTER_FUNCTION)
BOOLEAN NTAPI PtfFocusFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    )
{
    PPH_PROCESS_NODE processNode;
    PPH_PROCESS_NODE current;
    ULONG depth = 0;

    if (!FocusState.IsActive || !FocusState.FocusProcessId)
        return TRUE;

    processNode = (PPH_PROCESS_NODE)Node;

    if (!processNode || processNode->ProcessId == SYSTEM_IDLE_PROCESS_ID)
        return FALSE;

    for (current = processNode; current && depth < 4096; current = current->Parent, depth++)
    {
        if (current->ProcessId == FocusState.FocusProcessId)
            return TRUE;
    }

    return FALSE;
}

/**
 * Updates the focus state when a process is selected for focus.
 */
VOID PtfUpdateFocusState(
    _In_ HANDLE ProcessId
    )
{
    PPH_TN_FILTER_SUPPORT filterSupport;

    if (!ProcessId || ProcessId == SYSTEM_IDLE_PROCESS_ID || PH_IS_FAKE_PROCESS_ID(ProcessId))
        return;

    FocusState.FocusProcessId = ProcessId;
    FocusState.IsActive = TRUE;

    filterSupport = PhGetFilterSupportProcessTreeList();

    if (filterSupport)
    {
        if (!FocusState.FilterEntry)
        {
            FocusState.FilterEntry = PhAddTreeNewFilter(filterSupport, PtfFocusFilterCallback, NULL);
        }

        // Expand all nodes so hidden ancestors are traversed and the subtree is shown
        PhExpandAllProcessNodes(TRUE);

        // Apply filters to update visibility
        PhApplyTreeNewFilters(filterSupport);
    }
}

/**
 * Clears the focus state and removes the filter.
 */
VOID PtfClearFocusState(
    _In_ BOOLEAN ApplyFilters
    )
{
    PPH_TN_FILTER_SUPPORT filterSupport;

    if (!FocusState.IsActive && !FocusState.FilterEntry)
        return;

    FocusState.IsActive = FALSE;
    FocusState.FocusProcessId = NULL;

    filterSupport = PhGetFilterSupportProcessTreeList();

    if (filterSupport && FocusState.FilterEntry)
    {
        PhRemoveTreeNewFilter(filterSupport, FocusState.FilterEntry);
        FocusState.FilterEntry = NULL;

        if (ApplyFilters)
        {
            // Re-apply filters to show all processes again
            PhApplyTreeNewFilters(filterSupport);
        }
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfUnloadCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PtfClearFocusState(FALSE);
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfProcessItemsUpdatedCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_TN_FILTER_SUPPORT filterSupport;
    BOOLEAN focusFound = FALSE;
    BOOLEAN needsRestructure = FALSE;

    if (!FocusState.IsActive)
        return;

    filterSupport = PhGetFilterSupportProcessTreeList();

    if (!filterSupport || !filterSupport->NodeList)
        return;

    for (ULONG i = 0; i < filterSupport->NodeList->Count; i++)
    {
        PPH_PROCESS_NODE node = (PPH_PROCESS_NODE)filterSupport->NodeList->Items[i];
        BOOLEAN shouldBeVisible;

        if (!node)
            continue;

        if (node->ProcessId == FocusState.FocusProcessId)
        {
            PPH_PROCESS_NODE ancestor;
            ULONG depth = 0;

            focusFound = TRUE;

            // Keep hidden ancestors expanded so TreeNew always reaches the focused node
            for (ancestor = node->Parent; ancestor && depth < 4096; ancestor = ancestor->Parent, depth++)
            {
                if (!ancestor->Node.Expanded)
                {
                    ancestor->Node.Expanded = TRUE;
                    needsRestructure = TRUE;
                }
            }
        }

        shouldBeVisible = PhApplyTreeNewFiltersToNode(filterSupport, &node->Node);

        if (node->Node.Visible != shouldBeVisible)
        {
            node->Node.Visible = shouldBeVisible;

            if (!node->Node.Visible && node->Node.Selected)
                node->Node.Selected = FALSE;

            needsRestructure = TRUE;
        }
    }

    if (!focusFound)
    {
        // Focused process has exited and been removed; restore the full process tree
        PtfClearFocusState(TRUE);
    }
    else if (needsRestructure && filterSupport->TreeNewHandle)
    {
        TreeNew_NodesStructured(filterSupport->TreeNewHandle);
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI PtfMainMenuInitializingCallback(
    _In_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_PLUGIN_MENU_INFORMATION menuInfo = Parameter;
    PPH_EMENU_ITEM menuItem;
    ULONG insertIndex;

    if (menuInfo->u.MainMenu.SubMenuIndex != PH_MENU_ITEM_LOCATION_VIEW)
        return;

    if (!FocusState.IsActive)
        return;

    if (menuItem = PhFindEMenuItem(menuInfo->Menu, 0, NULL, PHAPP_ID_VIEW_EXPANDALL))
        insertIndex = PhIndexOfEMenuItem(menuInfo->Menu, menuItem) + 1;
    else
        insertIndex = ULONG_MAX;

    menuItem = PhPluginCreateEMenuItem(
        PluginInstance,
        0,
        ID_PROCESS_CLEAR_FOCUS_SUBTREE,
        L"&Clear subtree focus",
        NULL
        );
    PhInsertEMenuItem(menuInfo->Menu, menuItem, insertIndex);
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
    ULONG focusFlags = 0;

    if (menuInfo->u.Process.NumberOfProcesses == 1)
    {
        processItem = menuInfo->u.Process.Processes[0];
    }

    if (!processItem ||
        PH_IS_FAKE_PROCESS_ID(processItem->ProcessId) ||
        processItem->ProcessId == SYSTEM_IDLE_PROCESS_ID)
    {
        focusFlags = PH_EMENU_DISABLED;
    }

    miscMenu = PhFindEMenuItem(menuInfo->Menu, 0, NULL, PHAPP_ID_PROCESS_MISCELLANEOUS);

    if (miscMenu)
    {
        if (!FocusState.IsActive || (processItem && processItem->ProcessId != FocusState.FocusProcessId))
        {
            menuItem = PhPluginCreateEMenuItem(
                PluginInstance,
                focusFlags,
                ID_PROCESS_FOCUS_SUBTREE,
                L"Focus on this &subtree",
                processItem ? processItem->ProcessId : NULL
                );
            PhInsertEMenuItem(miscMenu, menuItem, ULONG_MAX);
        }

        if (FocusState.IsActive)
        {
            menuItem = PhPluginCreateEMenuItem(
                PluginInstance,
                0,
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
            HANDLE processId = (HANDLE)menuItem->Context;

            if (processId)
            {
                PtfUpdateFocusState(processId);
            }
        }
        break;
    case ID_PROCESS_CLEAR_FOCUS_SUBTREE:
        {
            PtfClearFocusState(TRUE);
        }
        break;
    }
}

LOGICAL DllMain(
    _In_ HINSTANCE Instance,
    _In_ ULONG Reason,
    _Reserved_ PVOID Reserved
    )
{
    switch (Reason)
    {
    case DLL_PROCESS_ATTACH:
        {
            PPH_PLUGIN_INFORMATION info;

            WPP_INIT_TRACING(PLUGIN_NAME);

            PluginInstance = PhRegisterPlugin(PLUGIN_NAME, Instance, &info);

            if (!PluginInstance)
                return FALSE;

            info->DisplayName = L"Process Tree Focus";
            info->Description = L"Focuses the process tree on a selected process and its descendants.";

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
                PhGetGeneralCallback(GeneralCallbackMainMenuInitializing),
                PtfMainMenuInitializingCallback,
                NULL,
                &MainMenuInitializingCallbackRegistration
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
        }
        break;
    }

    return TRUE;
}
