set(C_SAMPLES
        CodingData
        CreatingCertificateRequest
        CreatingHash
        CryptAcquireContext
        CryptMessages
        DecryptFile
        DecryptKey
        DerivingSessionKey
        DuplicatingHash
        DuplicatingSessionKey
        EncryptContainer
        EncryptFile
        EncryptKey
        EnumeratingProviders
        ExportInFile
        ExportingCertificate
        ExportingSessionKey
        FindContainerByCertificate
        KeyCopy
        PrfKeyMat
        SessionKeyParameters
        SigningHash
        SignUtility
        SILENT
        StreamMessage
)

foreach(sample ${C_SAMPLES})
    install(FILES ${sample}/${sample}.c DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/CSP/${sample} COMPONENT CPROcspd)
endforeach()

set(CPP_SAMPLES
        CPCA20
        CryptMsgSign
        InstallCert
        MSCA
        RetrievePending
        UnixEnroll
)

foreach(sample ${CPP_SAMPLES})
    install(FILES ${sample}/${sample}.cpp DESTINATION ${_CSP_STATIC_ROOT}/src/doxygen/CSP/${sample} COMPONENT CPROcspd)
endforeach()
