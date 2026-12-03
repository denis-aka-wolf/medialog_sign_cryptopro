add_subdirectory(WebClient)
add_subdirectory(WebClientKrn)
add_subdirectory(WebServer)
add_subdirectory(WebServerKrn)

install(FILES ReadMe.Txt DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/SSPI COMPONENT CPROcspd)
