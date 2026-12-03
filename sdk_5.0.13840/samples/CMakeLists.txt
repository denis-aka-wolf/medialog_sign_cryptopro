add_subdirectory(CSP)
add_subdirectory(SSPI)

set(CSP_GLIBCXX_USE_CXX11_ABI ON)
configure_file (
    ${CMAKE_CURRENT_SOURCE_DIR}/setenv.sh.in setenv.sh
    @ONLY
)

install(FILES ${CMAKE_BINARY_DIR}/CSP/doxygen/samples/setenv.sh DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen COMPONENT CPROcspd)
