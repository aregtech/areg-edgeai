# ##################################################################
# Areg Edge AI: Edge AI agent applications built on Areg SDK.
#
# Areg SDK is taken from the first that applies:
#   1. a local source tree:  -DFETCHCONTENT_SOURCE_DIR_AREG=<path to areg-sdk>
#   2. an installed package: find_package(areg CONFIG), for example from vcpkg
#      or 'cmake --install', with -DCMAKE_PREFIX_PATH=<prefix> if needed;
#   3. the Git repository:   AREG_SDK_GIT_REPO at AREG_SDK_GIT_TAG.
# llama.cpp is fetched the same way, LLAMA_GIT_REPO at LLAMA_GIT_TAG, or
# taken from -DFETCHCONTENT_SOURCE_DIR_LLAMA=<path to llama.cpp>.
# ##################################################################

cmake_minimum_required(VERSION 3.25)

project(areg-edgeai
        VERSION 1.0.0
        DESCRIPTION "Edge AI agent service provider and consumer powered by Areg SDK"
        HOMEPAGE_URL "https://areg.tech"
        LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(EDGEAI_ROOT         "${CMAKE_CURRENT_LIST_DIR}")
set(EDGEAI_CMAKE_CONFIG "${EDGEAI_ROOT}/conf")
set(EDGEAI_BASE         "${EDGEAI_ROOT}/apps")
set(EDGEAI_MODELS       "${EDGEAI_ROOT}/models")

# Applications, Areg shared libraries, tools and models go to one folder.
if (NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

set(AREG_EDGEAI_EXES)

include("${EDGEAI_CMAKE_CONFIG}/setup.cmake")

include(GNUInstallDirs)
if (AREG_EDGEAI_QT_ENABLED)
    # Qt code generators run only for the applications, not for Areg SDK or llama.cpp.
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)
    include_directories("${EDGEAI_BASE}")
    include("${EDGEAI_BASE}/CMakeLists.txt")

    # The AI models go to the 'models' folder beside 'aiagent', copied again only when one changes.
    file(GLOB_RECURSE _edgeai_models CONFIGURE_DEPENDS "${EDGEAI_MODELS}/*")
    set(_edgeai_models_stamp "${CMAKE_CURRENT_BINARY_DIR}/edgeai-models-$<CONFIG>.stamp")
    add_custom_command(OUTPUT "${_edgeai_models_stamp}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:aiagent>/models"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${EDGEAI_MODELS}" "$<TARGET_FILE_DIR:aiagent>/models"
        COMMAND ${CMAKE_COMMAND} -E touch "${_edgeai_models_stamp}"
        DEPENDS ${_edgeai_models}
        COMMENT "Copying EdgeAI models beside aiagent"
        VERBATIM
    )
    add_custom_target(copy-edgeai-models ALL DEPENDS "${_edgeai_models_stamp}")
else()
    message(STATUS "AREG-EDGEAI: >>> Qt6 not available, skipping GUI application targets.")
endif()

# ---------------------------------------------------------
# Finalize applications
# ---------------------------------------------------------
foreach(APP ${AREG_EDGEAI_EXES})
    areg_edgeai_finalize_apps(${APP})
endforeach()
