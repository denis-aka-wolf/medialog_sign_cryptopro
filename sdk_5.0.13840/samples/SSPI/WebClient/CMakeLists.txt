set(DEVEL_FILES
        WebClient.c
        ReadMe.Txt
)

install(FILES ${DEVEL_FILES} DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/SSPI/WebClient COMPONENT CPROcspd)
