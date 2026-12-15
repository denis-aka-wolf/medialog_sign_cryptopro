namespace Medialog.SigningService;

public sealed class SigningServiceOptions
{
    public const string SectionName = "SigningService";
    public HttpsOptions Https { get; set; } = new();
    public BridgeOptions Bridge { get; set; } = new();
    public FileLoggingOptions Logging { get; set; } = new();
    public RegistryOptions Registry { get; set; } = new();
    public EnrollmentOptions Enrollment { get; set; } = new();
    public MedialogDatabaseOptions MedialogDatabase { get; set; } = new();

    public sealed class HttpsOptions
    {
        public int Port { get; set; } = 8443;

        /// <summary>
        /// CertificateOnly accepts any certificate that passes TLS chain, usage and validity
        /// validation. CertificateAndRegistry additionally requires an active registry entry.
        /// </summary>
        public string ClientTrustMode { get; set; } = "CertificateAndRegistry";
        public string[] TrustedClientThumbprints { get; set; } = [];
        public string[] AdminClientThumbprints { get; set; } = [];
    }

    public sealed class BridgeOptions
    {
        public string ExecutablePath { get; set; } = "";
        public int TimeoutSeconds { get; set; } = 90;
    }

    public sealed class RegistryOptions
    {
        public string DatabasePath { get; set; } = "%ProgramData%/Medialog/SigningService/data/client-registry.db";
        public string BackupDirectoryPath { get; set; } = "%ProgramData%/Medialog/SigningService/backups";
    }

    public sealed class EnrollmentOptions
    {
        public string FirstAdminBootstrapTokenPath { get; set; } = "%ProgramData%/Medialog/SigningService/data/first-admin-bootstrap.token";
    }

    public sealed class MedialogDatabaseOptions
    {
        public bool Enabled { get; set; }
        public string ConnectionStringEnvironmentVariable { get; set; } = "MEDIALOG_SQL_CONNECTION_STRING";
        public string ConnectionStringProtectedFilePath { get; set; } = "%ProgramData%/Medialog/SigningService/data/medialog-sql.connection";
        public string Schema { get; set; } = "dbo";
        public int ConnectTimeoutSeconds { get; set; } = 15;
        public int CommandTimeoutSeconds { get; set; } = 60;
        public int MaxSnapshotRows { get; set; } = 50000;
        public string ProtectionKeyDirectoryPath { get; set; } = "%ProgramData%/Medialog/SigningService/data/protection-keys";
    }

    public sealed class FileLoggingOptions
    {
        public string RootPath { get; set; } = "";
        public bool InteractionEnabled { get; set; }
        public int MaxReadBytes { get; set; } = 2 * 1024 * 1024;
    }
}
