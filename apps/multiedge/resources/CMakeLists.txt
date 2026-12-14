list(APPEND MULTIEDGE_TRANS
    "${MULTIEDGE_RESOURCE}/multiedge_en_US.ts"
)

list(APPEND MULTIEDGE_RES
    "${MULTIEDGE_RESOURCE}/multiedge.qrc"
)

list(APPEND EDGEDEVICE_HDR
    "${MULTIEDGE_RESOURCE}/NEMultiEdgeSettings.hpp"
)

if (WIN32)
    list(APPEND EDGEDEVICE_RC "${MULTIEDGE_RESOURCE}/edgedevice.rc")
    list(APPEND AIAGENT_RC    "${MULTIEDGE_RESOURCE}/aiagent.rc")
endif(WIN32)

qt_create_translation(MULTIEDGE_TRANS_FILES ${CMAKE_SOURCE_DIR} ${MULTIEDGE_TRANS})

# Code of the service interface, generated relative to the applications root.
addServiceInterfaceEx(gen_multiedge "${EDGEAI_BASE}" multiedge/resources/MultiEdge.siml)
