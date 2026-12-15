namespace Medialog.SigningService.Pki;

public sealed class PkiOptions
{
    public const string SectionName = "SigningService:Pki";

    public string RootCaSubject { get; set; } = "CN=Medialog Root CA";
    public string IssuingCaSubject { get; set; } = "CN=Medialog Issuing CA";
    public string ServerCertificateSubject { get; set; } = "CN=Medialog Signing Service";
    /// <summary>Primary client-facing DNS name or IP configured by the server installer.</summary>
    public string AdvertisedServerName { get; set; } = "";
    public string[] ServerDnsNames { get; set; } = ["localhost"];
    public int RsaKeySize { get; set; } = 3072;
    public int RootCaValidityDays { get; set; } = 10950;
    public int IssuingCaValidityDays { get; set; } = 7300;
    public int ServerCertificateValidityDays { get; set; } = 730;
    public int ClientCertificateValidityDays { get; set; } = 365;
    public PkiLifecycleOptions Lifecycle { get; set; } = new();

    public sealed class PkiLifecycleOptions
    {
        public bool Enabled { get; set; } = true;
        public int RenewalLeadTimeDays { get; set; } = 30;
        public int CheckIntervalHours { get; set; } = 6;
        public string StatePath { get; set; } =
            "%ProgramData%/Medialog/SigningService/data/pki-lifecycle.json";
    }
}
