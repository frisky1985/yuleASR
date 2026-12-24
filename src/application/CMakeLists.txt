# ASW (Application Software) Components CMakeLists.txt

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

# ASW Components
set(ASW_COMPONENTS
    communication_manager
    diagnostic_manager
    engine_control
    io_control
    mode_manager
    storage_manager
    vehicle_dynamics
    watchdog_manager
)

foreach(component ${ASW_COMPONENTS})
    file(GLOB ${component}_SOURCES 
        ${CMAKE_CURRENT_SOURCE_DIR}/${component}/src/*.c
    )
    
    if(${component}_SOURCES)
        add_library(${component} STATIC ${${component}_SOURCES})
        
        target_include_directories(${component}
            PUBLIC 
                ${CMAKE_CURRENT_SOURCE_DIR}/${component}/include
            PRIVATE
                ${CMAKE_SOURCE_DIR}/src/common/include
                ${CMAKE_CURRENT_SOURCE_DIR}/../rte/include
                ${CMAKE_CURRENT_SOURCE_DIR}/../platform/include
                ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/services/com/include
                ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/services/nvm/include
                ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/services/dcm/include
                ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/services/det/include
        )
        
        set_target_properties(${component} PROPERTIES
            C_STANDARD 99
            ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/asw
        )
        
        # Host-side unit tests for this component (only with BUILD_TESTING)
        if(BUILD_TESTING AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${component}/tests/CMakeLists.txt)
            add_subdirectory(${component}/tests)
        endif()
        
        message(STATUS "  ASW component: ${component}")
    endif()
endforeach()

# ASW Meta-Target
add_library(AswComponents INTERFACE)
target_link_libraries(AswComponents INTERFACE
    communication_manager
    diagnostic_manager
    engine_control
    io_control
    mode_manager
    storage_manager
    vehicle_dynamics
    watchdog_manager
)

message(STATUS "ASW configured (8 components)")
