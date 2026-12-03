set(DEVEL_FILES
        drtktls_srv_io.h
        drtktls_srv_linuxk.c
        ReadMe.Txt
        WebServerKrn.c
        WSKernelPart.c
        WSKernelPart.h
        WSMemSTDC.h
        WSMemSTDC.c
        WSUserIoctl.c
)

install(FILES ${DEVEL_FILES} DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/SSPI/WebServerKrn COMPONENT CPROcspd)
