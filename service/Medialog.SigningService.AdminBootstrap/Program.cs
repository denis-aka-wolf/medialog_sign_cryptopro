using System.Security.Cryptography.X509Certificates;
using Medialog.SigningService;
using Medialog.SigningService.Pki;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.Options;

try
{
    var arguments = ParseArguments(args);
    var configPath = Path.GetFullPath(GetRequired(arguments, "config"));
    var csrPath = Path.GetFullPath(GetRequired(arguments, "csr"));
    var displayName = GetRequired(arguments, "display-name");
    var certificatePath = Path.GetFullPath(GetRequired(arguments, "certificate-out"));
    var issuingPath = Path.GetFullPath(GetRequired(arguments, "issuing-ca-out"));
    var rootPath = Path.GetFullPath(GetRequired(arguments, "root-ca-out"));

    if (!File.Exists(configPath))
        throw new FileNotFoundException("Signing Service configuration file was not found.", configPath);
    if (!File.Exists(csrPath))
        throw new FileNotFoundException("Administrator CSR file was not found.", csrPath);

    var outputPaths = new[] { certificatePath, issuingPath, rootPath };
    if (outputPaths.Distinct(StringComparer.OrdinalIgnoreCase).Count() != outputPaths.Length)
        throw new ArgumentException("Certificate output paths must be different.");
    foreach (var path in outputPaths)
    {
        if (File.Exists(path))
            throw new IOException($"Refusing to overwrite existing output file: {path}");
        var directory = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(directory))
            Directory.CreateDirectory(directory);
    }

    var configuration = new ConfigurationBuilder()
        .SetBasePath(Path.GetDirectoryName(configPath)!)
        .AddJsonFile(Path.GetFileName(configPath), optional: false, reloadOnChange: false)
        .Build();

    var serviceOptions = configuration.GetSection(SigningServiceOptions.SectionName)
        .Get<SigningServiceOptions>() ?? new SigningServiceOptions();
    var pkiOptions = configuration.GetSection(PkiOptions.SectionName)
        .Get<PkiOptions>() ?? new PkiOptions();

    var pki = new PkiBootstrapService(pkiOptions).EnsureInitialized();
    var registry = new ClientRegistryStore(Options.Create(serviceOptions));
    await registry.InitializeAsync();

    var csrPem = await File.ReadAllTextAsync(csrPath);
    var clientId = Guid.NewGuid().ToString("N");
    var issuer = new ClientCertificateIssuer(pki.IssuingCaCertificate, pki.RootCaCertificate);
    using var clientCertificate = issuer.IssueClientCertificate(clientId, csrPem);

    // Stage public-only DER certificates before changing the registry.
    var suffix = ".bootstrap-tmp";
    var stagedCertificate = certificatePath + suffix;
    var stagedIssuing = issuingPath + suffix;
    var stagedRoot = rootPath + suffix;
    var stagedPaths = new[] { stagedCertificate, stagedIssuing, stagedRoot };
    foreach (var path in stagedPaths)
    {
        if (File.Exists(path))
            throw new IOException($"Refusing to overwrite an existing staging file: {path}");
    }

    var publishedPaths = new List<string>();
    var registryCommitted = false;
    try
    {
        await File.WriteAllBytesAsync(stagedCertificate, clientCertificate.Export(X509ContentType.Cert));
        await File.WriteAllBytesAsync(stagedIssuing, pki.IssuingCaCertificate.Export(X509ContentType.Cert));
        await File.WriteAllBytesAsync(stagedRoot, pki.RootCaCertificate.Export(X509ContentType.Cert));

        // Publish the public files before committing the administrator record. If file
        // publication fails, the registry remains empty and bootstrap can be retried.
        File.Move(stagedCertificate, certificatePath);
        publishedPaths.Add(certificatePath);
        File.Move(stagedIssuing, issuingPath);
        publishedPaths.Add(issuingPath);
        File.Move(stagedRoot, rootPath);
        publishedPaths.Add(rootPath);

        await registry.BootstrapFirstAdministratorAsync(
            clientId,
            displayName,
            clientCertificate.Thumbprint ?? string.Empty,
            clientCertificate.SerialNumber,
            clientCertificate.Subject,
            clientCertificate.Issuer,
            new DateTimeOffset(clientCertificate.NotBefore.ToUniversalTime()),
            new DateTimeOffset(clientCertificate.NotAfter.ToUniversalTime()));
        registryCommitted = true;
    }
    finally
    {
        TryDelete(stagedCertificate);
        TryDelete(stagedIssuing);
        TryDelete(stagedRoot);

        // If registry insertion failed, remove only files created by this invocation.
        // A crash in this narrow window can leave harmless public certificate files.
        if (!registryCommitted)
        {
            foreach (var path in publishedPaths)
                TryDelete(path);
        }
    }

    Console.WriteLine("First administrator successfully registered.");
    Console.WriteLine($"ClientId: {clientId}");
    Console.WriteLine($"Certificate thumbprint: {clientCertificate.Thumbprint}");
    Console.WriteLine($"Medialog Root CA thumbprint: {pki.RootCaCertificate.Thumbprint}");
    Console.WriteLine($"Client certificate (public only): {certificatePath}");
    Console.WriteLine($"Issuing CA certificate (public only): {issuingPath}");
    Console.WriteLine($"Root CA certificate (public only): {rootPath}");
    Console.WriteLine("The administrator private key was not imported or exported by this utility.");
    Console.WriteLine("Install the returned client certificate on the machine that created the CSR using certreq -accept -user.");
    return 0;
}
catch (Exception exception)
{
    Console.Error.WriteLine($"Bootstrap failed: {exception.Message}");
    return 1;
}

static Dictionary<string, string> ParseArguments(string[] values)
{
    var result = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
    for (var index = 0; index < values.Length; index++)
    {
        var key = values[index];
        if (!key.StartsWith("--", StringComparison.Ordinal) || index + 1 >= values.Length)
            throw new ArgumentException("Arguments must use --name value pairs.");
        if (!result.TryAdd(key[2..], values[++index]))
            throw new ArgumentException($"Duplicate argument: {key}");
    }
    return result;
}

static string GetRequired(IReadOnlyDictionary<string, string> values, string name)
{
    if (!values.TryGetValue(name, out var value) || string.IsNullOrWhiteSpace(value))
        throw new ArgumentException($"Required argument --{name} is missing.");
    return value;
}

static void TryDelete(string path)
{
    try
    {
        if (File.Exists(path))
            File.Delete(path);
    }
    catch
    {
        // Preserve the original bootstrap result; a leftover temporary public certificate is harmless.
    }
}
