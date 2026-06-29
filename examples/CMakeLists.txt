add_subdirectory(WidgetsDemo)

if(TARGET HandyWindowQuick)
    add_subdirectory(QuickDemo)
endif()

# WindowsManifest.rc already embeds RT_MANIFEST; MSVC would add another by default.
if(MSVC)
    foreach(demo_target IN ITEMS HandyWindowWidgetsDemo HandyWindowQuickDemo)
        if(TARGET ${demo_target})
            target_link_options(${demo_target} PRIVATE "/MANIFEST:NO")
        endif()
    endforeach()
endif()
