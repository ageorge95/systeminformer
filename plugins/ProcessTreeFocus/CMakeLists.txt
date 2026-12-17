#
# Copyright (c) 2024 System Informer Contributors
#
# This file is part of System Informer.
#

set(HEADERS
    "ptfocus.h"
    "resource.h"
    "trace.h"
)
source_group("Header Files" FILES ${HEADERS})

set(RESOURCES
    "version.rc"
)
source_group("Resource Files" FILES ${RESOURCES})

set(SOURCES
    "main.c"
)
source_group("Source Files" FILES ${SOURCES})

set(ALL_FILES
    ${HEADERS}
    ${RESOURCES}
    ${SOURCES}
)

si_add_plugin(ProcessTreeFocus ${ALL_FILES})

target_link_libraries(ProcessTreeFocus PRIVATE
    ntdll
)