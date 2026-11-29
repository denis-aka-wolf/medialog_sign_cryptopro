namespace Medialog.SigningService.Pki;

public sealed class PkiOptions
{
    public const string SectionName = "SigningService:Pki";

    public string RootCaSubject { get; set; } = "CN=Medialog Root CA";
    public string IssuingCaSubject { get; set; } = "CN=Medialog Issuing CA";
    public string ServerCertificateSubject { get; set; } = "CN=Medialog Signing Service";
    public string[] ServerDnsNames { get; set; } = ["localhost"];
    public int RsaKeySize { get; set; } = 3072;
    public int ServerCertificateValidityDays { get; set; } = 730;
}
