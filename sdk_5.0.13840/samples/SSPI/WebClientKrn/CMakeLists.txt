set(DEVEL_FILES
        drtktls_io.h
        drtktls_linuxk.c
        ReadMe.Txt
        WCKernelPart.c
        WCKernelPart.h
        WCMemSTDC.c
        WCMemSTDC.h
        WCUserIoctl.c
        WebClientKrn.c
)

install(FILES ${DEVEL_FILES} DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/SSPI/WebClientKrn COMPONENT CPROcspd)
