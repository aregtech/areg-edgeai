set(AREG_EDGEAI_QT_ENABLED OFF)

find_package(QT NAMES Qt6 Qt5 COMPONENTS Widgets LinguistTools QUIET)
if(QT_FOUND)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets LinguistTools)
    if(QT_VERSION_MAJOR GREATER_EQUAL 6)
        set(AREG_EDGEAI_QT_ENABLED ON)
    else()
        message(WARNING "AREG-EDGEAI: >>> Detected Qt${QT_VERSION_MAJOR}, but GUI applications require Qt6+. Building without GUI apps.")
    endif()
else()
    message(WARNING "AREG-EDGEAI: >>> Qt was not found. Building without GUI apps (aiagent, edgedevice). Install Qt6 to enable them.")
endif()

# Sources fetched by this project go to '<build>/packages'.
if (NOT FETCHCONTENT_BASE_DIR)
    set(FETCHCONTENT_BASE_DIR "${CMAKE_BINARY_DIR}/packages")
endif()
include(FetchContent)

# ---------------------------------------------------------
# Areg SDK: an installed package, or the sources
# ---------------------------------------------------------
set(AREG_SDK_GIT_REPO "https://github.com/aregtech/areg-sdk.git" CACHE STRING "Git repository to fetch Areg SDK from")
set(AREG_SDK_GIT_TAG  "master" CACHE STRING "Branch or tag of Areg SDK to fetch, for example 'master' or 'v2.0.0'")

FetchContent_Declare(areg
    GIT_REPOSITORY  "${AREG_SDK_GIT_REPO}"
    GIT_TAG         "${AREG_SDK_GIT_TAG}"
    GIT_SHALLOW     TRUE
    FIND_PACKAGE_ARGS CONFIG
)
FetchContent_MakeAvailable(areg)

if (areg_FOUND)
    message(STATUS "AREG-EDGEAI: >>> Using the installed Areg SDK package from '${areg_DIR}'")
    set(AREG_SDK_ROOT "${areg_DIR}")
else()
    message(STATUS "AREG-EDGEAI: >>> Using Areg SDK sources from '${areg_SOURCE_DIR}'")
    set(AREG_SDK_ROOT "${areg_SOURCE_DIR}")
endif()

# ---------------------------------------------------------
# llama.cpp build options
# ---------------------------------------------------------
set(LLAMA_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER   OFF CACHE BOOL "" FORCE)

set(GGML_OPENMP     ON  CACHE BOOL "" FORCE) # good default
set(LLAMA_NATIVE    OFF CACHE BOOL "" FORCE) # avoid CPU specific flags
set(GGML_CUDA       OFF CACHE BOOL "" FORCE) # explicitly off for now

# ---------------------------------------------------------
# Fetch llama.cpp
# ---------------------------------------------------------
set(LLAMA_GIT_REPO "https://github.com/ggml-org/llama.cpp.git" CACHE STRING "Git repository to fetch llama.cpp from")
set(LLAMA_GIT_TAG  "master" CACHE STRING "Branch or tag of llama.cpp to fetch")

FetchContent_Declare(llama
    GIT_REPOSITORY  "${LLAMA_GIT_REPO}"
    GIT_TAG         "${LLAMA_GIT_TAG}"
    GIT_SHALLOW     TRUE
)

FetchContent_MakeAvailable(llama)
set(LLAMA_ROOT "${llama_SOURCE_DIR}")

# ---------------------------------------------------------
# Sanity check
# ---------------------------------------------------------
if (NOT TARGET llama)
    message(FATAL_ERROR "llama.cpp was fetched but target 'llama' was not created")
endif()

# ---------------------------------------------------------
# Functions and macros
# ---------------------------------------------------------
function(areg_edgeai_finalize_apps TARGET_APP_NAME)
    if(${QT_VERSION} VERSION_LESS 6.1.0)
            set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER tech.areg.${TARGET_APP_NAME})
    endif()
    
    set_target_properties(  ${TARGET_APP_NAME} PROPERTIES
                            ${BUNDLE_ID_OPTION}
                            MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
                            MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
                            MACOSX_BUNDLE TRUE
                            WIN32_EXECUTABLE TRUE
            )
    
    # ---------------------------------------------------------
    # Qt Deployment for target executable
    # ---------------------------------------------------------
    if (WIN32)
        get_target_property(_qt_bin_dir Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(_qt_bin_dir "${_qt_bin_dir}" DIRECTORY)
        add_custom_command(TARGET ${TARGET_APP_NAME} POST_BUILD
            COMMAND "${_qt_bin_dir}/windeployqt.exe"
                    --no-opengl-sw
                    --no-compiler-runtime
                    --no-translations
                    --no-system-dxc-compiler
                    --no-quick-import
                    --no-ffmpeg
                    "$<TARGET_FILE:${TARGET_APP_NAME}>"
            COMMENT "'\${TARGET_APP_NAME}\': Deploying Qt runtime libraries for Win32"
        )
    elseif (APPLE)
        get_target_property(_qt_bin_dir Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(_qt_bin_dir "${_qt_bin_dir}" DIRECTORY)
        add_custom_command(TARGET ${TARGET_APP_NAME} POST_BUILD
            COMMAND "${_qt_bin_dir}/macdeployqt"
                    --no-opengl-sw
                    --no-compiler-runtime
                    --no-translations
                    --no-system-dxc-compiler
                    --no-quick-import
                    --no-ffmpeg
                    "$<TARGET_FILE:${TARGET_APP_NAME}>"
            COMMENT "'\${TARGET_APP_NAME}\': Deploying Qt runtime libraries for macOS"
        )
    else()
        message(STATUS "Qt deployment skipped on Linux (handled by system packaging)")
    endif()
        
    # Areg shared libraries and 'config/areg.init' beside the application.
    aregDeployRuntime(${TARGET_APP_NAME})

    if(QT_VERSION_MAJOR EQUAL 6)
            qt_finalize_executable(${TARGET_APP_NAME})
    endif()
    
    install(TARGETS ${TARGET_APP_NAME}
        BUNDLE DESTINATION .
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )

endfunction(areg_edgeai_finalize_apps)

message(STATUS "-------------------- CMakeLists Status Report Begin --------------------")
message(STATUS "AREG-EDGEAI: >>> Qt Version = \'${QT_VERSION_MAJOR}\'")
message(STATUS "AREG-EDGEAI: >>> GUI apps enabled = ${AREG_EDGEAI_QT_ENABLED}")
message(STATUS "AREG-EDGEAI: >>> CMAKE_PREFIX_PATH = ${CMAKE_PREFIX_PATH}")
message(STATUS "AREG-EDGEAI: >>> Areg SDK = ${AREG_SDK_ROOT}")
message(STATUS "AREG-EDGEAI: >>> llama.cpp = ${LLAMA_ROOT}")
message(STATUS "AREG-EDGEAI: >>> Output directory = ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
message(STATUS "-------------------- CMakeLists Status Report End ----------------------")
message(STATUS CMAKE_SOURCE_DIR = ${CMAKE_SOURCE_DIR})
