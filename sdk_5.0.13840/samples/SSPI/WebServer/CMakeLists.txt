set(DEVEL_FILES
        WebServer.c
        ReadMe.Txt
)

install(FILES ${DEVEL_FILES} DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/SSPI/WebServer COMPONENT CPROcspd)
