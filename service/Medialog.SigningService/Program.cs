using System.Diagnostics;
using System.Security.Cryptography;
using System.Text.Json;
using System.Net.Security;
using System.Security.Claims;
using System.Threading.RateLimiting;
using System.Security.Cryptography.X509Certificates;
using System.Security.Principal;
using System.Text.Json.Nodes;
using Medialog.SigningService;
using Medialog.SigningService.Pki;
using Microsoft.AspNetCore.Authentication.Certificate;
using Microsoft.AspNetCore.RateLimiting;
using Microsoft.AspNetCore.Server.Kestrel.Https;
using Microsoft.AspNetCore.Http.Features;
using Microsoft.AspNetCore.WebUtilities;
using Microsoft.Net.Http.Headers;

var builder = WebApplication.CreateBuilder(args);

builder.Host.UseWindowsService(options =>
{
    options.ServiceName = "Medialog CryptoPro Signing Service";
});

builder.Services.Configure<SigningServiceOptions>(
    builder.Configuration.GetSection(SigningServiceOptions.SectionName));
builder.Services.AddSingleton<DailyJsonLog>();
builder.Services.AddSingleton<BridgeProcessClient>();
builder.Services.AddSingleton<ClientRegistryStore>();
builder.Services.Configure<FormOptions>(options =>
{
    options.MultipartBodyLengthLimit = 34L * 1024 * 1024;
    options.ValueLengthLimit = 64 * 1024;
    options.MultipartHeadersLengthLimit = 16 * 1024;
});
builder.Services.AddRateLimiter(options =>
{
    options.RejectionStatusCode = StatusCodes.Status429TooManyRequests;
    options.AddPolicy("Enrollment", context => RateLimitPartition.GetFixedWindowLimiter(
        context.Connection.RemoteIpAddress?.ToString() ?? "unknown",
        _ => new FixedWindowRateLimiterOptions
        {
            PermitLimit = 5,
            Window = TimeSpan.FromMinutes(1),
            QueueLimit = 0,
            AutoReplenishment = true
        }));
});

var serviceOptions = builder.Configuration
    .GetSection(SigningServiceOptions.SectionName)
    .Get<SigningServiceOptions>() ?? new SigningServiceOptions();

if (serviceOptions.Https.Port is < 1 or > 65535)
    throw new InvalidOperationException("SigningService:Https:Port must be between 1 and 65535.");

if (!new[] { "CertificateOnly", "CertificateAndRegistry" }.Contains(
    serviceOptions.Https.ClientTrustMode, StringComparer.OrdinalIgnoreCase))
    throw new InvalidOperationException(
        "SigningService:Https:ClientTrustMode must be CertificateOnly or CertificateAndRegistry.");

var pkiOptions = builder.Configuration
    .GetSection(PkiOptions.SectionName)
    .Get<PkiOptions>() ?? new PkiOptions();

var pkiBootstrap = new PkiBootstrapService(pkiOptions);
var pkiResult = pkiBootstrap.EnsureInitialized();
var serverCertificate = pkiResult.ServerCertificate;
var clientCertificateIssuer = new ClientCertificateIssuer(
    pkiResult.IssuingCaCertificate, pkiResult.RootCaCertificate,
    pkiOptions.ClientCertificateValidityDays);

builder.Services.AddSingleton<IServerCertificateIssuer>(pkiBootstrap);
builder.Services.AddSingleton(sp => new PkiLifecycleManager(
    pkiOptions, pkiResult, sp.GetRequiredService<IServerCertificateIssuer>(),
    sp.GetRequiredService<ILogger<PkiLifecycleManager>>()));
builder.Services.AddHostedService(sp => sp.GetRequiredService<PkiLifecycleManager>());

PkiLifecycleManager pkiLifecycleManager = null!;

builder.WebHost.ConfigureKestrel(options =>
{
    options.Limits.MaxRequestBodySize = 34L * 1024 * 1024;
    var bindAddressText = builder.Configuration["SigningService:Https:BindAddress"] ?? "0.0.0.0";
if (!System.Net.IPAddress.TryParse(bindAddressText, out var bindAddress))
    throw new InvalidOperationException("SigningService:Https:BindAddress must be a valid IP address.");

options.Listen(bindAddress, serviceOptions.Https.Port, listen =>
    {
        // Supply the bootstrap certificate explicitly so Kestrel never falls back to
        // the ASP.NET Core developer certificate lookup in a Windows service.
        // OnAuthenticate below supplies the current certificate context (including
        // the issuing CA) for each TLS handshake and therefore supports rotation.
        listen.UseHttps(serverCertificate, https =>
        {
            https.OnAuthenticate = (_, sslOptions) =>
            {
                var activeServerCertificate = pkiLifecycleManager is null
                    ? serverCertificate
                    : pkiLifecycleManager.CurrentServerCertificate;
                sslOptions.ServerCertificateContext = SslStreamCertificateContext.Create(
                    activeServerCertificate,
                    new X509Certificate2Collection { pkiResult.IssuingCaCertificate },
                    offline: true);
            };
            https.ClientCertificateMode = ClientCertificateMode.AllowCertificate;
            https.SslProtocols = System.Security.Authentication.SslProtocols.Tls12 |
                                 System.Security.Authentication.SslProtocols.Tls13;
            // Client certificate revocation is enforced against the authoritative SQLite registry below.
            // CRL/OCSP publication is not implemented yet, so online chain revocation would reject
            // our internally-issued certificates that do not carry revocation endpoints.
            https.CheckCertificateRevocation = false;
        });
    });
});

var trustedClients = serviceOptions.Https.TrustedClientThumbprints
    .Select(CertificateStore.NormalizeThumbprint)
    .Where(value => value.Length > 0)
    .ToHashSet(StringComparer.OrdinalIgnoreCase);

var adminClients = serviceOptions.Https.AdminClientThumbprints
    .Select(CertificateStore.NormalizeThumbprint)
    .Where(value => value.Length > 0)
    .ToHashSet(StringComparer.OrdinalIgnoreCase);

builder.Services
    .AddAuthentication(CertificateAuthenticationDefaults.AuthenticationScheme)
    .AddCertificate(options =>
    {
        options.AllowedCertificateTypes = CertificateTypes.Chained;

        // Validate Medialog client certificates against this service's own PKI instead of
        // writing the CA certificates into the Windows CurrentUser or LocalMachine trust stores.
        // The root is the only trust anchor; the Issuing CA is supplied as an intermediate.
        options.ChainTrustValidationMode = X509ChainTrustMode.CustomRootTrust;
        options.CustomTrustStore.Add(pkiResult.RootCaCertificate);
        options.AdditionalChainCertificates.Add(pkiResult.IssuingCaCertificate);

        // Internal Medialog client certificates are checked against the SQLite registry in
        // OnCertificateValidated. CRL/OCSP distribution is a separate, not-yet-implemented gate.
        options.RevocationMode = X509RevocationMode.NoCheck;
        options.ValidateCertificateUse = true;
        options.ValidateValidityPeriod = true;
        options.Events = new CertificateAuthenticationEvents
        {
            OnCertificateValidated = async context =>
            {
                var thumbprint = CertificateStore.NormalizeThumbprint(
                    context.ClientCertificate?.Thumbprint);

                if (thumbprint.Length == 0)
                {
                    context.Fail("Client certificate thumbprint is missing.");
                    return;
                }

                var claims = new List<Claim>
                {
                    new Claim("client_thumbprint", thumbprint)
                };

                if (string.Equals(serviceOptions.Https.ClientTrustMode, "CertificateOnly",
                    StringComparison.OrdinalIgnoreCase))
                {
                    // The certificate middleware has already validated the chain, usage and
                    // validity period. This mode intentionally does not require a registry row.
                    claims.Add(new Claim(ClaimTypes.NameIdentifier, thumbprint));
                    claims.Add(new Claim("client_id", thumbprint));
                    claims.Add(new Claim(ClaimTypes.Role, "Client"));
                    if (adminClients.Contains(thumbprint))
                        claims.Add(new Claim(ClaimTypes.Role, "Admin"));
                    context.Principal = new ClaimsPrincipal(
                        new ClaimsIdentity(claims, context.Scheme.Name));
                    context.Success();
                    return;
                }

                var registry = context.HttpContext.RequestServices
                    .GetRequiredService<ClientRegistryStore>();
                var registered = await registry.FindCertificateAsync(
                    thumbprint, context.HttpContext.RequestAborted);

                if (registered is not null)
                {
                    if (!registered.IsActive)
                    {
                        context.Fail("Client certificate or client account is inactive.");
                        return;
                    }

                    claims.Add(new Claim(ClaimTypes.NameIdentifier, registered.ClientId));
                    claims.Add(new Claim("client_id", registered.ClientId));
                    claims.Add(new Claim("client_name", registered.DisplayName));
                    foreach (var role in registered.Roles)
                        claims.Add(new Claim(ClaimTypes.Role, role));
                }
                else if (trustedClients.Contains(thumbprint))
                {
                    // Temporary bootstrap path retained for initial administrator enrollment.
                    claims.Add(new Claim(ClaimTypes.NameIdentifier, thumbprint));
                    claims.Add(new Claim(ClaimTypes.Role, "Client"));
                    if (adminClients.Contains(thumbprint))
                        claims.Add(new Claim(ClaimTypes.Role, "Admin"));
                }
                else
                {
                    context.Fail("Client certificate is not registered with this Signing Service.");
                    return;
                }

                context.Principal = new ClaimsPrincipal(
                    new ClaimsIdentity(claims, context.Scheme.Name));
                context.Success();
            }
        };
    });

builder.Services.AddAuthorization(options =>
{
    options.AddPolicy("Admin", policy => policy.RequireRole("Admin"));
    options.AddPolicy("Client", policy => policy.RequireAuthenticatedUser().RequireClaim("client_id"));
    options.AddPolicy("SigningOperator", policy => policy.RequireRole("SigningOperator", "Admin"));
});

var app = builder.Build();
pkiLifecycleManager = app.Services.GetRequiredService<PkiLifecycleManager>();
var dailyLog = app.Services.GetRequiredService<DailyJsonLog>();
var registryStore = app.Services.GetRequiredService<ClientRegistryStore>();
await registryStore.InitializeAsync();
var bootstrapTokenPath = Path.GetFullPath(Environment.ExpandEnvironmentVariables(
    serviceOptions.Enrollment.FirstAdminBootstrapTokenPath));
var configuredBootstrapToken = File.Exists(bootstrapTokenPath)
    ? (await File.ReadAllTextAsync(bootstrapTokenPath)).Trim()
    : string.Empty;
var configuredBootstrapTokenHash = configuredBootstrapToken.Length >= 40
    ? SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(configuredBootstrapToken))
    : Array.Empty<byte>();
var bridge = app.Services.GetRequiredService<BridgeProcessClient>();
var logger = app.Services.GetRequiredService<ILoggerFactory>()
    .CreateLogger("SigningService");

app.Use(async (context, next) =>
{
    var timer = Stopwatch.StartNew();
    var exceptionLogged = false;
    try
    {
        await next();
    }
    catch (Exception exception)
    {
        var clientId = context.User.FindFirstValue("client_thumbprint");
        await dailyLog.ErrorAsync(
            "UNHANDLED_REQUEST_EXCEPTION",
            exception.GetType().FullName ?? "Exception",
            context.TraceIdentifier,
            clientId,
            CancellationToken.None);
        exceptionLogged = true;

        logger.LogError(exception, "Unhandled request exception. TraceId={TraceId}",
            context.TraceIdentifier);

        if (!context.Response.HasStarted)
        {
            context.Response.Clear();
            context.Response.StatusCode = StatusCodes.Status500InternalServerError;
            await context.Response.WriteAsJsonAsync(new
            {
                error = new
                {
                    code = "INTERNAL_ERROR",
                    message = "The Signing Service could not complete the request.",
                    correlationId = context.TraceIdentifier
                }
            });
        }
    }
    finally
    {
        timer.Stop();
        var clientId = context.User.FindFirstValue("client_thumbprint");
        if (!exceptionLogged && context.Response.StatusCode >= 400)
        {
            await dailyLog.ErrorAsync(
                "HTTP_REQUEST_FAILED",
                $"HTTP {context.Response.StatusCode}",
                context.TraceIdentifier,
                clientId,
                CancellationToken.None);
        }
        await dailyLog.InteractionAsync(
            context.Request.Method,
            context.Request.Path.Value ?? "/",
            context.Response.StatusCode,
            timer.ElapsedMilliseconds,
            clientId,
            CancellationToken.None);
    }
});

app.UseRateLimiter();
app.UseAuthentication();
app.UseAuthorization();

app.MapSigningApi();

app.MapGet("/api/v1/health", () => Results.Ok(new
{
    status = "ok",
    service = "Medialog CryptoPro Signing Service",
    version = typeof(SigningServiceOptions).Assembly.GetName().Version?.ToString(),
    pki = new
    {
        initialized = true,
        rootCaThumbprint = pkiResult.RootCaCertificate.Thumbprint,
        issuingCaThumbprint = pkiResult.IssuingCaCertificate.Thumbprint,
        serverCertificateThumbprint = pkiLifecycleManager.CurrentServerCertificate.Thumbprint,
        serverCertificateNotAfterUtc = pkiLifecycleManager.CurrentServerCertificate.NotAfter.ToUniversalTime(),
        serverCertificateNames = pkiOptions.ServerDnsNames,
        automaticRenewalEnabled = pkiOptions.Lifecycle.Enabled
    }
})).AllowAnonymous();

app.MapGet("/api/v1/pki/root", () => Results.Ok(new
{
    certificatePem = pkiResult.RootCaCertificate.ExportCertificatePem(),
    subject = pkiResult.RootCaCertificate.Subject,
    thumbprint = pkiResult.RootCaCertificate.Thumbprint,
    sha256Fingerprint = Convert.ToHexString(
        SHA256.HashData(pkiResult.RootCaCertificate.RawData)),
    notAfterUtc = pkiResult.RootCaCertificate.NotAfter.ToUniversalTime(),
    issuingCaCertificatePem = pkiResult.IssuingCaCertificate.ExportCertificatePem(),
    issuingCaSubject = pkiResult.IssuingCaCertificate.Subject,
    issuingCaSha256Fingerprint = Convert.ToHexString(
        SHA256.HashData(pkiResult.IssuingCaCertificate.RawData)),
    issuingCaNotAfterUtc = pkiResult.IssuingCaCertificate.NotAfter.ToUniversalTime(),
    trustNote = "The certificates are public, but receiving them over this connection does not establish trust. Verify sha256Fingerprint through an independent trusted channel before adding the Root CA to a trust store."
})).AllowAnonymous();

app.MapPost("/api/v1/enrollment/first-admin", async (
    FirstAdminBootstrapRequest request,
    CancellationToken cancellationToken) =>
{
    if (string.IsNullOrWhiteSpace(request.BootstrapToken) ||
        request.BootstrapToken.Length > 128 ||
        string.IsNullOrWhiteSpace(request.RequestId) ||
        !Guid.TryParseExact(request.RequestId, "N", out var parsedRequestId) ||
        string.IsNullOrWhiteSpace(request.DisplayName) ||
        request.DisplayName.Trim().Length > 200 ||
        string.IsNullOrWhiteSpace(request.CsrPem) ||
        request.CsrPem.Length > 64 * 1024)
        return Results.BadRequest(new { error = "Invalid first administrator enrollment request." });

    var suppliedTokenHash = SHA256.HashData(
        System.Text.Encoding.UTF8.GetBytes(request.BootstrapToken));
    var requestId = parsedRequestId.ToString("N");
    var csrSha256 = Convert.ToHexString(SHA256.HashData(
        System.Text.Encoding.UTF8.GetBytes(request.CsrPem)));

    IResult ExistingResult(FirstAdminBootstrapRecord record)
    {
        if (!CryptographicOperations.FixedTimeEquals(
                Convert.FromHexString(record.TokenHash), suppliedTokenHash) ||
            !string.Equals(record.RequestId, requestId, StringComparison.Ordinal) ||
            !string.Equals(record.CsrSha256, csrSha256, StringComparison.Ordinal))
            return Results.Conflict(new
            {
                error = "First administrator enrollment has already been completed. Start a new administrative recovery procedure if this is not the original request."
            });

        using var savedCertificate = X509CertificateLoader.LoadCertificate(record.CertificateDer);
        return Results.Ok(new
        {
            clientId = record.ClientId,
            certificatePem = savedCertificate.ExportCertificatePem(),
            issuingCaCertificatePem = pkiResult.IssuingCaCertificate.ExportCertificatePem(),
            rootCaCertificatePem = pkiResult.RootCaCertificate.ExportCertificatePem(),
            rootCaThumbprint = pkiResult.RootCaCertificate.Thumbprint,
            rootCaSha256Fingerprint = Convert.ToHexString(
                SHA256.HashData(pkiResult.RootCaCertificate.RawData)),
            thumbprint = savedCertificate.Thumbprint,
            notBeforeUtc = savedCertificate.NotBefore.ToUniversalTime(),
            notAfterUtc = savedCertificate.NotAfter.ToUniversalTime(),
            requestId,
            trustNote = "The public certificate chain is returned for installation. The Root CA must already have been independently verified and trusted."
        });
    }

    var previous = await registryStore.FindFirstAdminBootstrapAsync(cancellationToken);
    if (previous is not null)
        return ExistingResult(previous);

    if (configuredBootstrapTokenHash.Length != 32)
        return Results.Problem(
            title: "First administrator enrollment is not configured on this server.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    if (!CryptographicOperations.FixedTimeEquals(
        suppliedTokenHash, configuredBootstrapTokenHash))
        return Results.Json(new { error = "The first administrator bootstrap token is invalid." },
            statusCode: StatusCodes.Status401Unauthorized);

    if ((await registryStore.ListClientsAsync(cancellationToken)).Count != 0)
        return Results.Conflict(new { error = "First administrator bootstrap is permanently closed because the client registry is not empty." });

    var clientId = Guid.NewGuid().ToString("N");
    X509Certificate2 issuedCertificate;
    try
    {
        issuedCertificate = clientCertificateIssuer.IssueClientCertificate(
            clientId, request.CsrPem);
    }
    catch (ArgumentException)
    {
        return Results.BadRequest(new
        {
            error = "CSR is invalid or does not match the supported client certificate profile."
        });
    }
    catch (InvalidOperationException exception)
    {
        logger.LogError(exception, "First administrator certificate issuance is unavailable.");
        return Results.Problem(
            title: "First administrator certificate issuance is unavailable.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }

    using (issuedCertificate)
    {
        try
        {
            await registryStore.BootstrapFirstAdministratorWithTokenAsync(
                clientId,
                request.DisplayName,
                issuedCertificate.Thumbprint ?? string.Empty,
                issuedCertificate.SerialNumber,
                issuedCertificate.Subject,
                issuedCertificate.Issuer,
                new DateTimeOffset(issuedCertificate.NotBefore.ToUniversalTime()),
                new DateTimeOffset(issuedCertificate.NotAfter.ToUniversalTime()),
                Convert.ToHexString(suppliedTokenHash),
                requestId,
                csrSha256,
                issuedCertificate.Export(X509ContentType.Cert),
                cancellationToken);
        }
        catch (InvalidOperationException)
        {
            // A concurrent request may have won the one-time bootstrap transaction. Return the
            // saved public certificate only when the token, request ID and CSR all match exactly.
            var competing = await registryStore.FindFirstAdminBootstrapAsync(cancellationToken);
            if (competing is not null)
                return ExistingResult(competing);
            return Results.Conflict(new
            {
                error = "First administrator bootstrap is permanently closed or another enrollment request is in progress."
            });
        }

        await dailyLog.ServiceAsync("FIRST_ADMINISTRATOR_ENROLLED", new
        {
            clientId,
            thumbprint = issuedCertificate.Thumbprint,
            requestId
        }, cancellationToken);

        var stored = await registryStore.FindFirstAdminBootstrapAsync(cancellationToken);
        if (stored is null)
            return Results.Problem(
                title: "Administrator registration completed but its recovery record is unavailable.",
                statusCode: StatusCodes.Status503ServiceUnavailable);
        return ExistingResult(stored);
    }
}).AllowAnonymous().RequireRateLimiting("Enrollment");

app.MapPost("/api/v1/admin/clients/{clientId}/enrollment-invitations", async (
    string clientId,
    CreateEnrollmentInvitationRequest request,
    HttpContext httpContext,
    CancellationToken cancellationToken) =>
{
    var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
    try
    {
        var invitation = await registryStore.CreateEnrollmentInvitationAsync(
            clientId, actor, request.LifetimeMinutes, cancellationToken);
        if (invitation is null)
            return Results.NotFound(new { error = "Client was not found." });

        await dailyLog.ServiceAsync("CLIENT_ENROLLMENT_INVITATION_CREATED", new
        {
            invitation.ClientId,
            invitation.ExpiresUtc,
            actor
        }, cancellationToken);

        // The raw token is returned once. Only its SHA-256 hash is stored in SQLite.
        return Results.Ok(new
        {
            invitation.ClientId,
            invitation.Token,
            invitation.ExpiresUtc,
            note = "Deliver this token to the intended client through a trusted channel. It will not be shown again."
        });
    }
    catch (ArgumentOutOfRangeException exception)
    {
        return Results.BadRequest(new { error = exception.Message });
    }
    catch (InvalidOperationException exception)
    {
        return Results.Conflict(new { error = exception.Message });
    }
}).RequireAuthorization("Admin");

app.MapPost("/api/v1/enrollment/complete", async (
    CompleteEnrollmentRequest request,
    CancellationToken cancellationToken) =>
{
    if (string.IsNullOrWhiteSpace(request.InvitationToken) ||
        request.InvitationToken.Length > 128 ||
        string.IsNullOrWhiteSpace(request.CsrPem) ||
        request.CsrPem.Length > 64 * 1024)
        return Results.BadRequest(new { error = "Invalid enrollment request." });

    var clientId = await registryStore.FindEnrollmentClientIdAsync(
        request.InvitationToken, cancellationToken);
    if (clientId is null)
        return Results.BadRequest(new { error = "Enrollment invitation is invalid, expired, revoked or already used." });

    X509Certificate2 issuedCertificate;
    try
    {
        issuedCertificate = clientCertificateIssuer.IssueClientCertificate(clientId, request.CsrPem);
    }
    catch (ArgumentException)
    {
        return Results.BadRequest(new { error = "CSR is invalid or does not match the supported client certificate profile." });
    }
    catch (InvalidOperationException exception)
    {
        logger.LogError(exception, "Client certificate issuance is unavailable.");
        return Results.Problem(
            title: "Client certificate issuance is unavailable.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }

    using (issuedCertificate)
    {
        var registered = await registryStore.CompleteEnrollmentAsync(
            request.InvitationToken,
            issuedCertificate.Thumbprint ?? string.Empty,
            issuedCertificate.SerialNumber,
            issuedCertificate.Subject,
            issuedCertificate.Issuer,
            new DateTimeOffset(issuedCertificate.NotBefore.ToUniversalTime()),
            new DateTimeOffset(issuedCertificate.NotAfter.ToUniversalTime()),
            cancellationToken);

        if (!registered)
            return Results.Conflict(new { error = "Enrollment invitation is invalid, expired, revoked or already used." });

        await dailyLog.ServiceAsync("CLIENT_CERTIFICATE_ISSUED", new
        {
            clientId,
            thumbprint = issuedCertificate.Thumbprint,
            serialNumber = issuedCertificate.SerialNumber
        }, cancellationToken);

        return Results.Ok(new
        {
            clientId,
            certificatePem = issuedCertificate.ExportCertificatePem(),
            issuingCaCertificatePem = pkiResult.IssuingCaCertificate.ExportCertificatePem(),
            rootCaCertificatePem = pkiResult.RootCaCertificate.ExportCertificatePem(),
            rootCaThumbprint = pkiResult.RootCaCertificate.Thumbprint,
            thumbprint = issuedCertificate.Thumbprint,
            notBeforeUtc = issuedCertificate.NotBefore.ToUniversalTime(),
            notAfterUtc = issuedCertificate.NotAfter.ToUniversalTime(),
            trustNote = "Receiving the root certificate here does not establish trust. Verify rootCaThumbprint through an independent trusted channel before trusting this CA."
        });
    }
}).AllowAnonymous().RequireRateLimiting("Enrollment");

app.MapPost("/api/v1/certificates/renew", async (
    RenewClientCertificateRequest request,
    HttpContext context,
    CancellationToken cancellationToken) =>
{
    var clientId = context.User.FindFirst("client_id")?.Value;
    var previousThumbprint = context.User.FindFirst("client_thumbprint")?.Value;
    if (!Guid.TryParseExact(clientId, "N", out _) ||
        string.IsNullOrWhiteSpace(previousThumbprint) ||
        string.IsNullOrWhiteSpace(request.CsrPem) || request.CsrPem.Length > 64 * 1024)
        return Results.BadRequest(new { error = "A registered client certificate and valid CSR are required." });

    X509Certificate2 replacement;
    try
    {
        replacement = clientCertificateIssuer.IssueClientCertificate(clientId!, request.CsrPem);
    }
    catch (ArgumentException)
    {
        return Results.BadRequest(new { error = "CSR is invalid or does not match the supported client certificate profile." });
    }

    using (replacement)
    {
        var renewed = await registryStore.RenewCertificateAsync(
            clientId!, previousThumbprint!, replacement.Thumbprint ?? string.Empty,
            replacement.SerialNumber, replacement.Subject, replacement.Issuer,
            new DateTimeOffset(replacement.NotBefore.ToUniversalTime()),
            new DateTimeOffset(replacement.NotAfter.ToUniversalTime()), cancellationToken);
        if (!renewed)
            return Results.Conflict(new { error = "The presented certificate is no longer active for this client." });

        await dailyLog.ServiceAsync("CLIENT_CERTIFICATE_RENEWED", new
        {
            clientId, previousThumbprint, newThumbprint = replacement.Thumbprint
        }, cancellationToken);

        return Results.Ok(new
        {
            clientId,
            certificatePem = replacement.ExportCertificatePem(),
            issuingCaCertificatePem = pkiResult.IssuingCaCertificate.ExportCertificatePem(),
            rootCaCertificatePem = pkiResult.RootCaCertificate.ExportCertificatePem(),
            rootCaThumbprint = pkiResult.RootCaCertificate.Thumbprint,
            thumbprint = replacement.Thumbprint,
            notBeforeUtc = replacement.NotBefore.ToUniversalTime(),
            notAfterUtc = replacement.NotAfter.ToUniversalTime(),
            previousCertificateRevoked = true
        });
    }
}).RequireAuthorization("Client");

app.MapGet("/api/v1/pki/revocations", async (CancellationToken cancellationToken) =>
{
    var generatedUtc = DateTimeOffset.UtcNow;
    var revoked = await registryStore.ListRevokedCertificatesAsync(cancellationToken);
    var payload = new
    {
        schemaVersion = 1,
        issuerThumbprint = pkiResult.IssuingCaCertificate.Thumbprint,
        generatedUtc,
        revokedCertificates = revoked
    };
    var payloadBytes = JsonSerializer.SerializeToUtf8Bytes(payload);
    using var issuerKey = pkiResult.IssuingCaCertificate.GetRSAPrivateKey();
    if (issuerKey is null)
        return Results.Problem(title: "Issuing CA signing key is unavailable.",
            statusCode: StatusCodes.Status503ServiceUnavailable);

    var signature = issuerKey.SignData(payloadBytes, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
    return Results.Ok(new
    {
        contentType = "application/vnd.medialog.revocation-manifest+json",
        signatureAlgorithm = "RSASSA-PKCS1-v1_5-SHA256",
        payloadBase64 = Convert.ToBase64String(payloadBytes),
        signatureBase64 = Convert.ToBase64String(signature),
        signingCertificatePem = pkiResult.IssuingCaCertificate.ExportCertificatePem()
    });
}).AllowAnonymous();

app.MapGet("/api/v1/admin/clients", async (CancellationToken cancellationToken) =>
{
    var clients = await registryStore.ListClientsAsync(cancellationToken);
    return Results.Ok(clients);
}).RequireAuthorization("Admin");

app.MapPost("/api/v1/admin/clients", async (
    CreateClientRequest request,
    HttpContext httpContext,
    CancellationToken cancellationToken) =>
{
    try
    {
        var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
        var client = await registryStore.CreateClientAsync(
            request.DisplayName, request.Roles, actor, cancellationToken);
        await dailyLog.ServiceAsync("CLIENT_REGISTRY_CLIENT_CREATED", new
        {
            clientId = client.ClientId,
            actor,
            client.DisplayName,
            client.Roles
        }, cancellationToken);
        return Results.Created("/api/v1/admin/clients", client);
    }
    catch (ArgumentException exception)
    {
        return Results.BadRequest(new { error = exception.Message });
    }
}).RequireAuthorization("Admin");

app.MapPut("/api/v1/admin/clients/{clientId}/status", async (
    string clientId,
    UpdateClientStatusRequest request,
    HttpContext httpContext,
    CancellationToken cancellationToken) =>
{
    try
    {
        var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
        var updated = await registryStore.UpdateClientStatusAsync(
            clientId, request.Status, actor, cancellationToken);
        if (!updated)
            return Results.NotFound(new { error = "Client was not found." });

        await dailyLog.ServiceAsync("CLIENT_REGISTRY_STATUS_CHANGED", new
        {
            clientId,
            actor,
            status = request.Status
        }, cancellationToken);
        return Results.NoContent();
    }
    catch (ArgumentException exception)
    {
        return Results.BadRequest(new { error = exception.Message });
    }
    catch (InvalidOperationException exception)
    {
        return Results.Conflict(new { error = exception.Message });
    }
}).RequireAuthorization("Admin");

app.MapPut("/api/v1/admin/clients/{clientId}/roles", async (
    string clientId,
    UpdateClientRolesRequest request,
    HttpContext httpContext,
    CancellationToken cancellationToken) =>
{
    try
    {
        var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
        var updated = await registryStore.UpdateClientRolesAsync(
            clientId, request.Roles, actor, cancellationToken);
        if (!updated)
            return Results.NotFound(new { error = "Client was not found." });

        await dailyLog.ServiceAsync("CLIENT_REGISTRY_ROLES_CHANGED", new
        {
            clientId,
            actor,
            roles = request.Roles
        }, cancellationToken);
        return Results.NoContent();
    }
    catch (ArgumentException exception)
    {
        return Results.BadRequest(new { error = exception.Message });
    }
    catch (InvalidOperationException exception)
    {
        return Results.Conflict(new { error = exception.Message });
    }
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/clients/{clientId}/certificates", async (
    string clientId,
    CancellationToken cancellationToken) =>
{
    var certificates = await registryStore.ListCertificatesAsync(clientId, cancellationToken);
    return Results.Ok(certificates);
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/registry/audit", async (
    int? limit,
    CancellationToken cancellationToken) =>
{
    var audit = await registryStore.ListAuditAsync(limit ?? 100, cancellationToken);
    return Results.Ok(audit);
}).RequireAuthorization("Admin");

app.MapPost("/api/v1/admin/registry/backup", async (CancellationToken cancellationToken) =>
{
    try
    {
        var backup = await registryStore.CreateBackupAsync(cancellationToken);
        await dailyLog.ServiceAsync("REGISTRY_BACKUP_CREATED", new
        {
            backup.CreatedUtc, backup.SizeBytes, backup.IntegrityCheck
        }, cancellationToken);
        return Results.Ok(backup);
    }
    catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
    {
        throw;
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync("REGISTRY_BACKUP_FAILED",
            exception.GetType().FullName ?? "Exception", cancellationToken: cancellationToken);
        return Results.Problem(
            title: "Client registry backup failed.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/pki/lifecycle", () =>
    Results.Ok(pkiLifecycleManager.GetStatus()))
    .RequireAuthorization("Admin");

app.MapPost("/api/v1/admin/pki/server-certificate/rotate", async (
    HttpContext httpContext, CancellationToken cancellationToken) =>
{
    var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
    try
    {
        var result = await pkiLifecycleManager.RotateServerCertificateAsync(actor, true, cancellationToken);
        await dailyLog.ServiceAsync("PKI_SERVER_TLS_ROTATED", new
        {
            actor, result.Code, result.Thumbprint, result.NotAfterUtc
        }, cancellationToken);
        return Results.Ok(result);
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync("PKI_SERVER_TLS_ROTATION_FAILED",
            exception.GetType().FullName ?? "Exception", cancellationToken: cancellationToken);
        return Results.Problem(title: "Server TLS certificate rotation failed.",
            detail: exception.Message, statusCode: StatusCodes.Status503ServiceUnavailable);
    }
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/diagnostics", async (CancellationToken cancellationToken) =>
{
    var identity = WindowsIdentity.GetCurrent();
    var identitySid = identity.User?.Value ?? string.Empty;
    var identityType = identitySid.StartsWith("S-1-5-80-", StringComparison.OrdinalIgnoreCase)
        ? "VirtualServiceAccount"
        : identitySid is "S-1-5-18" or "S-1-5-19" or "S-1-5-20"
            ? "BuiltInServiceAccount"
            : "UserAccount";
    var signerStoreLocation = StoreLocation.CurrentUser;
    var signerStoreLocationName = signerStoreLocation == StoreLocation.CurrentUser
        ? "CurrentUser"
        : "LocalMachine";
    var configuredBridgePath = serviceOptions.Bridge.ExecutablePath;
    var bridgeExecutable = string.IsNullOrWhiteSpace(configuredBridgePath)
        ? string.Empty
        : Path.IsPathRooted(configuredBridgePath)
            ? configuredBridgePath
            : Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, configuredBridgePath));

    JsonObject? bridgeStatus = null;
    string? bridgeErrorType = null;
    string? bridgeErrorMessage = null;
    try
    {
        bridgeStatus = await bridge.InvokeAsync(
            new JsonObject { ["action"] = "status" }, cancellationToken);
    }
    catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
    {
        throw;
    }
    catch (Exception exception)
    {
        bridgeErrorType = exception.GetType().Name;
        bridgeErrorMessage = exception.Message;
        logger.LogWarning(exception, "Bridge diagnostic probe failed.");
        await dailyLog.ErrorAsync(
            "BRIDGE_DIAGNOSTIC_PROBE_FAILED",
            bridgeErrorType,
            cancellationToken: cancellationToken);
    }

    var bridgeRuntimeReady =
        bridgeStatus?["cadesDllLoaded"]?.GetValue<bool>() == true &&
        (bridgeStatus?["cryptoProProviderCount"]?.GetValue<int>() ?? 0) > 0;
    var expectedBridgeStore = signerStoreLocationName + @"\MY";
    var bridgeStoreMatchesIdentity = string.Equals(
        bridgeStatus?["certificateStore"]?.GetValue<string>(),
        expectedBridgeStore,
        StringComparison.OrdinalIgnoreCase);
    if (bridgeStatus is not null && !bridgeRuntimeReady)
        bridgeErrorType = "BridgeRuntimeNotReady";

    var certificateStoreReadable = false;
    var certificateCount = 0;
    var certificatesWithPrivateKeys = 0;
    string? certificateStoreErrorType = null;
    try
    {
        // The service's own Root CA, Issuing CA and HTTPS certificate remain in CurrentUser\\My.
        using var store = new X509Store(StoreName.My, StoreLocation.CurrentUser);
        store.Open(OpenFlags.ReadOnly | OpenFlags.OpenExistingOnly);
        certificateCount = store.Certificates.Count;
        certificatesWithPrivateKeys = store.Certificates
            .OfType<X509Certificate2>().Count(certificate => certificate.HasPrivateKey);
        certificateStoreReadable = true;
    }
    catch (Exception exception)
    {
        certificateStoreErrorType = exception.GetType().Name;
    }

    var signerStoreReadable = false;
    var signerCertificateCount = 0;
    var signerCertificatesWithPrivateKeys = 0;
    string? signerStoreErrorType = null;
    try
    {
        // Match Native Bridge: regular user identities use CurrentUser; service identities use LocalMachine.
        using var store = new X509Store(StoreName.My, signerStoreLocation);
        store.Open(OpenFlags.ReadOnly | OpenFlags.OpenExistingOnly);
        signerCertificateCount = store.Certificates.Count;
        signerCertificatesWithPrivateKeys = store.Certificates
            .OfType<X509Certificate2>().Count(certificate => certificate.HasPrivateKey);
        signerStoreReadable = true;
    }
    catch (Exception exception)
    {
        signerStoreErrorType = exception.GetType().Name;
    }

    return Results.Ok(new
    {
        status = bridgeRuntimeReady && signerStoreReadable && bridgeStoreMatchesIdentity ? "ok" : "degraded",
        service = "running",
        version = typeof(SigningServiceOptions).Assembly.GetName().Version?.ToString(),
        processIdentity = identity.Name,
        processIdentitySid = identitySid,
        identityType,
        signerCertificateStoreLocation = signerStoreLocationName,
        bridgeStoreMatchesIdentity,
        userName = Environment.UserName,
        userProfilePath = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),
        userProfileDirectoryExists = Directory.Exists(
            Environment.GetFolderPath(Environment.SpecialFolder.UserProfile)),
        appDataPath = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        machineName = Environment.MachineName,
        sessionId = Process.GetCurrentProcess().SessionId,
        httpsPort = serviceOptions.Https.Port,
        bridge = new
        {
            available = bridgeRuntimeReady,
            executableConfigured = !string.IsNullOrWhiteSpace(configuredBridgePath),
            executableExists = bridgeExecutable.Length > 0 && File.Exists(bridgeExecutable),
            executablePath = bridgeExecutable,
            errorType = bridgeErrorType,
            errorMessage = bridgeErrorMessage,
            status = bridgeStatus
        },
        currentUserCertificateStore = new
        {
            readable = certificateStoreReadable,
            certificateCount,
            certificatesWithPrivateKeys,
            errorType = certificateStoreErrorType
        },
        signerCertificateStore = new
        {
            location = signerStoreLocationName,
            readable = signerStoreReadable,
            certificateCount = signerCertificateCount,
            certificatesWithPrivateKeys = signerCertificatesWithPrivateKeys,
            errorType = signerStoreErrorType
        }
    });
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/status", async (CancellationToken cancellationToken) =>
{
    try
    {
        var bridgeStatus = await bridge.InvokeAsync(
            new JsonObject { ["action"] = "status" }, cancellationToken);
        var bridgeRuntimeReady =
            bridgeStatus["cadesDllLoaded"]?.GetValue<bool>() == true &&
            (bridgeStatus["cryptoProProviderCount"]?.GetValue<int>() ?? 0) > 0;
        if (!bridgeRuntimeReady)
            return Results.Problem(
                title: "CryptoPro Bridge runtime is not ready.",
                detail: "The Bridge process started, but CAdES Runtime or CryptoPro CSP providers are unavailable in the service process context.",
                statusCode: StatusCodes.Status503ServiceUnavailable);

        var windowsIdentity = WindowsIdentity.GetCurrent();
        var result = new
        {
            service = "running",
            processIdentity = windowsIdentity.Name,
            userName = Environment.UserName,
            machineName = Environment.MachineName,
            sessionId = Process.GetCurrentProcess().SessionId,
            httpsPort = serviceOptions.Https.Port,
            clientCertificateAuthentication = "mTLS",
            bridge = bridgeStatus
        };

        await dailyLog.ServiceAsync("ADMIN_STATUS_CHECKED", new
        {
            result.service,
            result.processIdentity,
            result.httpsPort
        }, cancellationToken);

        return Results.Ok(result);
    }
    catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
    {
        throw;
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync(
            "BRIDGE_STATUS_FAILED",
            exception.GetType().FullName ?? "Exception",
            cancellationToken: cancellationToken);

        return Results.Problem(
            title: "CryptoPro Bridge is unavailable.",
            detail: $"Check CryptoPro CSP, CAdES Runtime, service identity and Native Bridge installation. " +
                $"Diagnostic: {exception.GetType().Name}: {exception.Message}",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
}).RequireAuthorization("Admin");

app.MapPost("/api/v1/admin/certificates/import-pkcs12", async (
    HttpContext httpContext,
    BridgeProcessClient bridge,
    DailyJsonLog dailyLog,
    ILogger<Program> logger,
    CancellationToken cancellationToken) =>
{
    const long maxFileBytes = 32L * 1024 * 1024;
    if (!MediaTypeHeaderValue.TryParse(httpContext.Request.ContentType, out var mediaType) ||
        !string.Equals(mediaType.MediaType.Value, "multipart/form-data", StringComparison.OrdinalIgnoreCase))
        return Results.BadRequest(new { code = "MULTIPART_REQUIRED", message = "Ожидается multipart/form-data с certificateBundle и password." });

    var boundary = HeaderUtilities.RemoveQuotes(mediaType.Boundary).Value;
    if (string.IsNullOrWhiteSpace(boundary) || boundary.Length > 128)
        return Results.BadRequest(new { code = "INVALID_MULTIPART_BOUNDARY", message = "Некорректная multipart boundary." });

    byte[]? uploadedBytes = null;
    string? uploadedFileName = null;
    byte[]? passwordBytes = null;
    void ClearMultipartSecrets()
    {
        if (uploadedBytes is not null) CryptographicOperations.ZeroMemory(uploadedBytes);
        if (passwordBytes is not null) CryptographicOperations.ZeroMemory(passwordBytes);
    }
    try
    {
        var reader = new MultipartReader(boundary, httpContext.Request.Body)
        {
            BodyLengthLimit = maxFileBytes + 16 * 1024
        };
        MultipartSection? section;
        while ((section = await reader.ReadNextSectionAsync(cancellationToken)) is not null)
        {
            if (!ContentDispositionHeaderValue.TryParse(section.ContentDisposition, out var disposition))
            {
                ClearMultipartSecrets();
                return Results.BadRequest(new { code = "INVALID_MULTIPART_SECTION", message = "Некорректный заголовок multipart-части." });
            }

            var fieldName = HeaderUtilities.RemoveQuotes(disposition.Name).Value;
            if (string.Equals(fieldName, "certificateBundle", StringComparison.Ordinal))
            {
                if (!disposition.FileName.HasValue || uploadedBytes is not null)
                {
                    ClearMultipartSecrets();
                    return Results.BadRequest(new { code = "INVALID_KEYSTORE_PART", message = "Должна быть передана ровно одна файловая часть certificateBundle." });
                }

                uploadedFileName = Path.GetFileName(HeaderUtilities.RemoveQuotes(disposition.FileName).Value ?? "certificate.pfx");
                var extension = Path.GetExtension(uploadedFileName);
                if (!string.Equals(extension, ".pfx", StringComparison.OrdinalIgnoreCase) &&
                    !string.Equals(extension, ".p12", StringComparison.OrdinalIgnoreCase))
                {
                    ClearMultipartSecrets();
                    return Results.BadRequest(new { code = "INVALID_FILE_EXTENSION", message = "Для переноса закрытого ключа требуется PKCS#12 файл .pfx или .p12." });
                }

                await using var buffer = new MemoryStream();
                var chunk = new byte[81920];
                try
                {
                    while (true)
                    {
                        var read = await section.Body.ReadAsync(chunk, cancellationToken);
                        if (read == 0) break;
                        if (buffer.Length + read > maxFileBytes)
                        {
                            ClearMultipartSecrets();
                            return Results.BadRequest(new { code = "INVALID_FILE_SIZE", message = "Размер PKCS#12 не должен превышать 32 MiB." });
                        }
                        await buffer.WriteAsync(chunk.AsMemory(0, read), cancellationToken);
                    }
                    uploadedBytes = buffer.ToArray();
                }
                finally
                {
                    CryptographicOperations.ZeroMemory(chunk);
                    if (buffer.TryGetBuffer(out var fileBuffer))
                        CryptographicOperations.ZeroMemory(fileBuffer.Array!.AsSpan(fileBuffer.Offset, checked((int)buffer.Length)));
                }
                if (uploadedBytes is null || uploadedBytes.Length == 0)
                {
                    ClearMultipartSecrets();
                    return Results.BadRequest(new { code = "INVALID_FILE_SIZE", message = "PKCS#12 файл пуст." });
                }
            }
            else if (string.Equals(fieldName, "password", StringComparison.Ordinal))
            {
                if (passwordBytes is not null)
                {
                    ClearMultipartSecrets();
                    return Results.BadRequest(new { code = "DUPLICATE_PASSWORD_FIELD", message = "Поле password должно передаваться один раз." });
                }
                await using var passwordBuffer = new MemoryStream();
                var passwordChunk = new byte[4096];
                try
                {
                    while (true)
                    {
                        var read = await section.Body.ReadAsync(passwordChunk, cancellationToken);
                        if (read == 0) break;
                        if (passwordBuffer.Length + read > 16 * 1024)
                        {
                            ClearMultipartSecrets();
                            return Results.BadRequest(new { code = "PASSWORD_TOO_LONG", message = "Длина парольного поля превышает допустимый предел." });
                        }
                        await passwordBuffer.WriteAsync(passwordChunk.AsMemory(0, read), cancellationToken);
                    }
                    passwordBytes = passwordBuffer.ToArray();
                }
                finally
                {
                    CryptographicOperations.ZeroMemory(passwordChunk);
                    if (passwordBuffer.TryGetBuffer(out var passwordBufferSegment))
                        CryptographicOperations.ZeroMemory(passwordBufferSegment.Array!.AsSpan(passwordBufferSegment.Offset, checked((int)passwordBuffer.Length)));
                }
            }
            else
            {
                ClearMultipartSecrets();
                return Results.BadRequest(new { code = "UNEXPECTED_MULTIPART_FIELD", message = "Передано неизвестное multipart-поле." });
            }
        }
    }
    catch (InvalidDataException)
    {
        ClearMultipartSecrets();
        return Results.BadRequest(new { code = "INVALID_MULTIPART", message = "Некорректный или слишком большой multipart/form-data запрос." });
    }
    catch
    {
        ClearMultipartSecrets();
        throw;
    }

    if (uploadedBytes is null || uploadedFileName is null)
    {
        ClearMultipartSecrets();
        return Results.BadRequest(new { code = "KEYSTORE_FILE_REQUIRED", message = "Не передан файл certificateBundle." });
    }
    if (passwordBytes is null || passwordBytes.Length == 0)
    {
        ClearMultipartSecrets();
        return Results.BadRequest(new { code = "PFX_PASSWORD_REQUIRED", message = "Укажите пароль PKCS#12." });
    }

    char[] password;
    try
    {
        password = new System.Text.UTF8Encoding(false, true).GetChars(passwordBytes);
    }
    catch (System.Text.DecoderFallbackException)
    {
        ClearMultipartSecrets();
        return Results.BadRequest(new { code = "INVALID_PASSWORD_ENCODING", message = "Пароль должен быть корректным UTF-8." });
    }
    finally
    {
        CryptographicOperations.ZeroMemory(passwordBytes);
    }

    var pfxBytes = uploadedBytes;
    X509Certificate2Collection certificates;
    try
    {
        // Import directly in the service process identity and persist the key in
        // the machine keyset. Do not mark the imported private key exportable.
        certificates = X509CertificateLoader.LoadPkcs12Collection(
            pfxBytes,
            password.AsSpan(),
            X509KeyStorageFlags.MachineKeySet | X509KeyStorageFlags.PersistKeySet);
    }
    catch (CryptographicException)
    {
        CryptographicOperations.ZeroMemory(pfxBytes);
        Array.Clear(password, 0, password.Length);
        return Results.BadRequest(new { code = "INVALID_PKCS12_OR_PASSWORD", message = "Не удалось открыть PKCS#12. Проверьте формат файла и пароль." });
    }
    finally
    {
        CryptographicOperations.ZeroMemory(pfxBytes);
        Array.Clear(password, 0, password.Length);
    }

    if (certificates.Count is < 1 or > 200)
    {
        foreach (var certificate in certificates) certificate.Dispose();
        return Results.BadRequest(new { code = "INVALID_CERTIFICATE_COUNT", message = "PKCS#12 должен содержать от 1 до 200 сертификатов." });
    }

    var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
    var signerStoreLocation = StoreLocation.CurrentUser;
    string? temporaryDirectory = null;
    try
    {
        var privateKeyCertificates = certificates.Cast<X509Certificate2>()
            .Where(certificate => certificate.HasPrivateKey)
            .ToList();
        if (privateKeyCertificates.Count != 1 ||
            privateKeyCertificates[0].Extensions.OfType<X509BasicConstraintsExtension>()
                .FirstOrDefault()?.CertificateAuthority == true)
            return Results.BadRequest(new
            {
                code = "PKCS12_SIGNER_CERTIFICATE_COUNT",
                message = "В PKCS#12 должен находиться ровно один конечный сертификат подписанта с закрытым ключом."
            });

        var signerCertificate = privateKeyCertificates[0];
        var basicConstraints = signerCertificate.Extensions
            .OfType<X509BasicConstraintsExtension>().FirstOrDefault();
        if (basicConstraints?.CertificateAuthority == true)
            return Results.BadRequest(new { code = "CA_CERTIFICATE_CANNOT_SIGN", message = "CA-сертификат нельзя импортировать как сертификат подписанта." });

        var now = DateTime.UtcNow;
        if (now < signerCertificate.NotBefore.ToUniversalTime() ||
            now > signerCertificate.NotAfter.ToUniversalTime())
            return Results.BadRequest(new { code = "SIGNER_CERTIFICATE_OUTSIDE_VALIDITY", message = "Сертификат подписанта не действует на текущую дату." });

        var keyUsage = signerCertificate.Extensions.OfType<X509KeyUsageExtension>().FirstOrDefault();
        if (keyUsage is not null && (keyUsage.KeyUsages & X509KeyUsageFlags.DigitalSignature) == 0)
            return Results.BadRequest(new { code = "SIGNER_CERTIFICATE_KEY_USAGE_INVALID", message = "Сертификат не разрешает цифровую подпись (DigitalSignature)." });

        var publicKeyOid = signerCertificate.PublicKey.Oid.Value;
        if (publicKeyOid is not ("1.2.643.2.2.19" or "1.2.643.7.1.1.1.1" or "1.2.643.7.1.1.1.2"))
            return Results.BadRequest(new { code = "UNSUPPORTED_SIGNING_KEY_ALGORITHM", message = "Поддерживаются только ГОСТ 2001 и ГОСТ 2012-256/512, реализованные Native Bridge." });

        // Install the end-entity certificate in the service profile read by Native Bridge.
        using (var signerCertificateStore = new X509Store(StoreName.My, signerStoreLocation))
        {
            signerCertificateStore.Open(OpenFlags.ReadWrite);
            var existing = signerCertificateStore.Certificates.Find(
                X509FindType.FindByThumbprint, signerCertificate.Thumbprint, validOnly: false);
            var alreadyInstalledWithKey = existing.Cast<X509Certificate2>()
                .Any(certificate => certificate.HasPrivateKey);
            foreach (var match in existing) match.Dispose();
            if (!alreadyInstalledWithKey)
            {
                signerCertificateStore.Add(signerCertificate);
            }
        }

        // Intermediates are installed for chain building. A root certificate
        // from an uploaded PFX is deliberately NOT added to Trusted Root.
        var intermediates = certificates.Cast<X509Certificate2>().Where(certificate =>
        {
            var constraints = certificate.Extensions.OfType<X509BasicConstraintsExtension>().FirstOrDefault();
            var isCa = constraints?.CertificateAuthority == true;
            var selfIssued = certificate.SubjectName.RawData.AsSpan()
                .SequenceEqual(certificate.IssuerName.RawData);
            return isCa && !selfIssued;
        }).ToList();
        foreach (var intermediate in intermediates)
        {
            using var caStore = new X509Store(StoreName.CertificateAuthority, StoreLocation.CurrentUser);
            caStore.Open(OpenFlags.ReadWrite);
            var existing = caStore.Certificates.Find(
                X509FindType.FindByThumbprint, intermediate.Thumbprint, validOnly: false);
            var alreadyInstalled = existing.Count > 0;
            foreach (var match in existing) match.Dispose();
            if (!alreadyInstalled)
                caStore.Add(intermediate);
        }

        // A successful store write is not enough: prove that the service
        // identity can open the CryptoPro key and create and verify CAdES.
        temporaryDirectory = Path.Combine(Path.GetTempPath(), "MedialogSign-Pkcs12-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(temporaryDirectory);
        var inputPath = Path.Combine(temporaryDirectory, "import-test.txt");
        var signaturePath = Path.Combine(temporaryDirectory, "import-test.p7s");
        await File.WriteAllTextAsync(inputPath,
            "Medialog Sign CryptoPro PKCS#12 import verification",
            new System.Text.UTF8Encoding(false), cancellationToken);

        await bridge.InvokeAsync(new JsonObject
        {
            ["action"] = "sign-detached",
            ["inputPath"] = inputPath,
            ["outputPath"] = signaturePath,
            ["thumbprint"] = signerCertificate.Thumbprint,
            ["profile"] = "CAdES-BES"
        }, cancellationToken);

        var verification = await bridge.InvokeAsync(new JsonObject
        {
            ["action"] = "verify-detached",
            ["inputPath"] = inputPath,
            ["signaturePath"] = signaturePath,
            ["profile"] = "CAdES-BES"
        }, cancellationToken);
        if (verification["valid"]?.GetValue<bool>() != true)
            throw new CryptographicException("CryptoPro CAdES test signature did not pass verification.");

        await dailyLog.ServiceAsync("ADMIN_PKCS12_SIGNING_CERTIFICATE_IMPORTED", new
        {
            actor,
            fileName = uploadedFileName,
            fileSizeBytes = pfxBytes.Length,
            thumbprint = signerCertificate.Thumbprint,
            subject = signerCertificate.Subject,
            signerStore = "CurrentUser\\MY",
            intermediateCount = intermediates.Count,
            cadesTest = "passed"
        }, cancellationToken);

        return Results.Ok(new
        {
            success = true,
            thumbprint = signerCertificate.Thumbprint,
            subject = signerCertificate.Subject,
            issuer = signerCertificate.Issuer,
            store = "CurrentUser\\MY",
            hasPrivateKey = true,
            cadesSigningTest = true,
            cadesVerificationTest = true,
            intermediateCertificatesInstalled = intermediates.Count,
            rootCertificatesInstalled = 0,
            message = "Закрытый ключ импортирован в машинный контейнер CryptoPro под учётной записью службы. Сертификат установлен и тестовая CAdES-подпись проверена."
        });
    }
    catch (CryptographicException exception) when ((exception.HResult & 0xFFFF) == 5)
    {
        await dailyLog.ErrorAsync("ADMIN_PKCS12_IMPORT_DENIED",
            "The Signing Service identity cannot write the signer certificate or open the imported CryptoPro key container.",
            actor, cancellationToken: CancellationToken.None);
        return Results.Problem(
            title: "У учётной записи службы недостаточно прав для установки ключа.",
            detail: "Проверьте доступ service identity к профилю CurrentUser\\MY и импортированному CryptoPro machine keyset.",
            statusCode: StatusCodes.Status403Forbidden);
    }
    catch (UnauthorizedAccessException)
    {
        await dailyLog.ErrorAsync("ADMIN_PKCS12_IMPORT_DENIED",
            "The Signing Service identity cannot write the signer certificate or CryptoPro machine key container.",
            actor, cancellationToken: CancellationToken.None);
        return Results.Problem(
            title: "У учётной записи службы недостаточно прав для импорта PKCS#12.",
            detail: "Импорт не выполняется с повышением привилегий. Проверьте разрешения service identity на CurrentUser\\MY и CryptoPro machine keyset.",
            statusCode: StatusCodes.Status403Forbidden);
    }
    catch (CryptographicException exception)
    {
        await dailyLog.ErrorAsync("ADMIN_PKCS12_IMPORT_FAILED",
            exception.GetType().Name, actor, cancellationToken: CancellationToken.None);
        logger.LogError(exception, "PKCS#12 import or CryptoPro signing validation failed.");
        return Results.Problem(
            title: "Не удалось установить закрытый ключ или проверить CAdES-подпись.",
            detail: "CryptoPro не подтвердил доступ службы к импортированному ключу. Проверьте формат PKCS#12, CSP в сертификате и права контейнера.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync("ADMIN_PKCS12_IMPORT_FAILED",
            exception.GetType().Name, actor, cancellationToken: CancellationToken.None);
        logger.LogError(exception, "PKCS#12 import failed.");
        return Results.Problem(
            title: "Не удалось импортировать PKCS#12.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
    finally
    {
        if (temporaryDirectory is not null)
        {
            try { Directory.Delete(temporaryDirectory, recursive: true); }
            catch (Exception cleanupException) { logger.LogWarning(cleanupException, "Could not remove PKCS#12 verification files."); }
        }
        foreach (var certificate in certificates)
            certificate.Dispose();
    }
})
.RequireAuthorization("Admin")
.DisableAntiforgery();

app.MapPost("/api/v1/admin/certificates/import-p7b", async (
    HttpRequest request,
    HttpContext httpContext,
    CancellationToken cancellationToken) =>
{
    const long maxFileBytes = 32L * 1024 * 1024;
    if (!request.HasFormContentType)
        return Results.BadRequest(new { code = "MULTIPART_REQUIRED", message = "Ожидается multipart/form-data с полем certificateBundle." });

    IFormCollection form;
    try
    {
        form = await request.ReadFormAsync(cancellationToken);
    }
    catch (InvalidDataException)
    {
        return Results.BadRequest(new { code = "INVALID_MULTIPART", message = "Не удалось разобрать multipart/form-data." });
    }

    var file = form.Files.GetFile("certificateBundle");
    if (file is null)
        return Results.BadRequest(new { code = "CERTIFICATE_BUNDLE_REQUIRED", message = "Не передан файл certificateBundle." });
    if (!string.Equals(Path.GetExtension(file.FileName), ".p7b", StringComparison.OrdinalIgnoreCase))
        return Results.BadRequest(new { code = "INVALID_FILE_EXTENSION", message = "Допускаются только файлы с расширением .p7b." });
    if (file.Length is < 1 or > maxFileBytes)
        return Results.BadRequest(new { code = "INVALID_FILE_SIZE", message = "Размер P7B должен быть от 1 байта до 32 MiB." });

    byte[] bundleBytes;
    await using (var buffer = new MemoryStream((int)file.Length))
    {
        await file.CopyToAsync(buffer, cancellationToken);
        if (buffer.Length != file.Length || buffer.Length > maxFileBytes)
            return Results.BadRequest(new { code = "INVALID_FILE_SIZE", message = "Фактический размер файла не соответствует допустимому диапазону." });
        bundleBytes = buffer.ToArray();
    }

    X509Certificate2Collection certificates;
    try
    {
        certificates = new X509Certificate2Collection();
        certificates.Import(bundleBytes);
    }
    catch (CryptographicException)
    {
        return Results.BadRequest(new { code = "INVALID_PKCS7", message = "Файл не является корректным PKCS#7/P7B набором сертификатов." });
    }
    finally
    {
        CryptographicOperations.ZeroMemory(bundleBytes);
    }

    if (certificates.Count == 0 || certificates.Count > 200)
    {
        foreach (var certificate in certificates) certificate.Dispose();
        return Results.BadRequest(new { code = "INVALID_CERTIFICATE_COUNT", message = "P7B должен содержать от 1 до 200 сертификатов." });
    }

    var imported = new List<object>();
    var actor = httpContext.User.FindFirstValue("client_thumbprint") ?? "unknown";
    // Keep imported certificates in the service profile. The Native Bridge
    // uses CurrentUser\\MY as its primary signer store; LocalMachine\\MY is
    // read-only legacy fallback for certificates installed by older releases.
    var signerLocation = StoreLocation.CurrentUser;

    try
    {
        // Validate and classify the complete bundle before changing any certificate store.
        var plan = certificates.Cast<X509Certificate2>().Select(certificate =>
        {
            if (certificate.HasPrivateKey)
                throw new CryptographicException("PKCS#7 certificate unexpectedly contains a private key.");
            var constraints = certificate.Extensions
                .OfType<X509BasicConstraintsExtension>()
                .FirstOrDefault();
            var isCa = constraints?.CertificateAuthority == true;
            var isSelfIssued = certificate.SubjectName.RawData.AsSpan().SequenceEqual(certificate.IssuerName.RawData);
            var storeName = isCa
                ? (isSelfIssued ? StoreName.Root : StoreName.CertificateAuthority)
                : StoreName.My;
            var storeLocation = StoreLocation.CurrentUser;
            return (Certificate: certificate, StoreName: storeName, StoreLocation: storeLocation,
                Kind: storeName == StoreName.Root ? "root" :
                      storeName == StoreName.CertificateAuthority ? "intermediate" : "end-entity");
        }).ToList();

        foreach (var item in plan)
        {
            using var store = new X509Store(item.StoreName, item.StoreLocation);
            store.Open(OpenFlags.ReadWrite);
            var existing = store.Certificates.Find(
                X509FindType.FindByThumbprint, item.Certificate.Thumbprint, validOnly: false);
            var alreadyInstalled = existing.Count > 0;
            foreach (var match in existing) match.Dispose();
            if (!alreadyInstalled)
                store.Add(item.Certificate);

            imported.Add(new
            {
                thumbprint = item.Certificate.Thumbprint,
                subject = item.Certificate.Subject,
                issuer = item.Certificate.Issuer,
                kind = item.Kind,
                store = (item.StoreLocation == StoreLocation.LocalMachine ? "LocalMachine\\" : "CurrentUser\\") +
                        (item.StoreName == StoreName.My ? "My" :
                         item.StoreName == StoreName.Root ? "Root" : "CA"),
                alreadyInstalled
            });
        }

        await dailyLog.ServiceAsync("ADMIN_P7B_CERTIFICATES_IMPORTED", new
        {
            actor,
            fileName = Path.GetFileName(file.FileName),
            fileSizeBytes = file.Length,
            certificateCount = imported.Count,
            rootCertificates = plan.Count(x => x.StoreName == StoreName.Root),
            intermediateCertificates = plan.Count(x => x.StoreName == StoreName.CertificateAuthority),
            endEntityCertificates = plan.Count(x => x.StoreName == StoreName.My),
            certificates = plan.Select(x => new
            {
                x.Certificate.Thumbprint,
                kind = x.Kind,
                store = x.StoreLocation + "\\" + x.StoreName.ToString()
            }).ToArray()
        }, cancellationToken);

        return Results.Ok(new
        {
            success = true,
            fileName = Path.GetFileName(file.FileName),
            certificateCount = imported.Count,
            signerStoreLocation = signerLocation.ToString(),
            certificates = imported,
            warning = "Корневой CA устанавливается только в CurrentUser\\Root профиля службы, не во все Windows-пользователи. Операция доступна только Admin и записывается в аудит. P7B не содержит закрытых ключей."
        });
    }
    catch (UnauthorizedAccessException)
    {
        await dailyLog.ErrorAsync("ADMIN_P7B_CERTIFICATE_IMPORT_DENIED",
            "The Signing Service identity cannot write to one or more certificate stores.",
            null, actor, cancellationToken: CancellationToken.None);
        return Results.Problem(
            title: "У учётной записи службы недостаточно прав для установки сертификатов.",
            detail: "Проверьте права service identity на CurrentUser\\Root, CurrentUser\\CA и CurrentUser\\MY.",
            statusCode: StatusCodes.Status403Forbidden);
    }
    catch (CryptographicException exception) when ((exception.HResult & 0xFFFF) == 5)
    {
        await dailyLog.ErrorAsync("ADMIN_P7B_CERTIFICATE_IMPORT_DENIED",
            "The Signing Service identity cannot write to one or more certificate stores.",
            actor, cancellationToken: CancellationToken.None);
        return Results.Problem(
            title: "У учётной записи службы недостаточно прав для установки сертификатов.",
            detail: "Проверьте права service identity на целевые хранилища сертификатов Windows.",
            statusCode: StatusCodes.Status403Forbidden);
    }
    catch (CryptographicException exception)
    {
        await dailyLog.ErrorAsync("ADMIN_P7B_CERTIFICATE_IMPORT_FAILED",
            exception.GetType().Name, null, actor, cancellationToken: CancellationToken.None);
        return Results.BadRequest(new { code = "CERTIFICATE_IMPORT_FAILED", message = "Не удалось проверить или установить сертификаты из P7B." });
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync("ADMIN_P7B_CERTIFICATE_IMPORT_FAILED",
            exception.GetType().Name, actor, cancellationToken: CancellationToken.None);
        logger.LogError(exception, "P7B certificate import failed.");
        return Results.Problem(title: "Не удалось установить сертификаты из P7B.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
    finally
    {
        foreach (var certificate in certificates)
            certificate.Dispose();
    }
})
.RequireAuthorization("Admin")
.DisableAntiforgery();

app.MapGet("/api/v1/admin/certificates", async (CancellationToken cancellationToken) =>
{
    try
    {
        var data = await bridge.InvokeAsync(
            new JsonObject { ["action"] = "list-certificates" }, cancellationToken);
        return Results.Ok(data);
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync(
            "CERTIFICATE_ENUMERATION_FAILED",
            exception.GetType().FullName ?? "Exception",
            cancellationToken: cancellationToken);
        return Results.Problem(
            title: "CryptoPro certificate enumeration failed.",
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
}).RequireAuthorization("Admin");

app.MapPost("/api/v1/admin/diagnostics/signing-test/{thumbprint}", async (
    string thumbprint,
    CancellationToken cancellationToken) =>
{
    var normalizedThumbprint = CertificateStore.NormalizeThumbprint(thumbprint);
    if (normalizedThumbprint.Length != 40)
        return Results.BadRequest(new
        {
            code = "INVALID_THUMBPRINT",
            message = "A complete SHA-1 certificate thumbprint is required."
        });

    var workDirectory = Path.Combine(
        Path.GetTempPath(), "MedialogSign-CryptoPro-Test-" + Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(workDirectory);
    var inputPath = Path.Combine(workDirectory, "diagnostic.txt");
    var signaturePath = Path.Combine(workDirectory, "diagnostic.p7s");

    try
    {
        await File.WriteAllTextAsync(
            inputPath,
            "Medialog Sign CryptoPro service identity signing diagnostic",
            new System.Text.UTF8Encoding(false),
            cancellationToken);

        await bridge.InvokeAsync(new JsonObject
        {
            ["action"] = "sign-detached",
            ["inputPath"] = inputPath,
            ["outputPath"] = signaturePath,
            ["thumbprint"] = normalizedThumbprint,
            ["profile"] = "CAdES-BES"
        }, cancellationToken);

        var verification = await bridge.InvokeAsync(new JsonObject
        {
            ["action"] = "verify-detached",
            ["inputPath"] = inputPath,
            ["signaturePath"] = signaturePath,
            ["profile"] = "CAdES-BES"
        }, cancellationToken);

        var valid = verification["valid"]?.GetValue<bool>() == true &&
                    verification["apiSucceeded"]?.GetValue<bool>() == true;

        await dailyLog.ServiceAsync("ADMIN_CRYPTO_SIGNING_TEST", new
        {
            certificateThumbprint = normalizedThumbprint,
            valid,
            processIdentity = WindowsIdentity.GetCurrent().Name
        }, cancellationToken);

        return Results.Ok(new
        {
            success = valid,
            profile = "CAdES-BES",
            detached = true,
            certificateThumbprint = normalizedThumbprint,
            processIdentity = WindowsIdentity.GetCurrent().Name,
            verificationStatus = verification["status"]?.GetValue<string>()
        });
    }
    catch (BridgeOperationException exception)
    {
        await dailyLog.ErrorAsync(
            "ADMIN_CRYPTO_SIGNING_TEST_FAILED",
            exception.Code,
            cancellationToken: CancellationToken.None);
        return Results.Problem(
            title: "CryptoPro service-identity signing test failed.",
            detail: exception.Code,
            statusCode: StatusCodes.Status422UnprocessableEntity);
    }
    catch (Exception exception)
    {
        await dailyLog.ErrorAsync(
            "ADMIN_CRYPTO_SIGNING_TEST_FAILED",
            exception.GetType().FullName ?? "Exception",
            cancellationToken: CancellationToken.None);
        return Results.Problem(
            title: "CryptoPro service-identity signing test failed.",
            detail: exception.GetType().Name,
            statusCode: StatusCodes.Status503ServiceUnavailable);
    }
    finally
    {
        try { if (Directory.Exists(workDirectory)) Directory.Delete(workDirectory, recursive: true); }
        catch (Exception cleanupError)
        {
            logger.LogWarning(cleanupError, "Could not remove CryptoPro diagnostic temporary directory.");
        }
    }
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/logging", () => Results.Ok(new
{
    errorLoggingEnabled = true,
    interactionLoggingEnabled = dailyLog.InteractionEnabled,
    logRoot = builder.Configuration[$"{SigningServiceOptions.SectionName}:Logging:RootPath"]
})).RequireAuthorization("Admin");

app.MapPut("/api/v1/admin/logging", async (
    LoggingUpdateRequest request,
    CancellationToken cancellationToken) =>
{
    dailyLog.SetInteractionEnabled(request.InteractionLoggingEnabled);
    await dailyLog.ServiceAsync("LOGGING_CONFIGURATION_CHANGED", new
    {
        errorLoggingEnabled = true,
        interactionLoggingEnabled = request.InteractionLoggingEnabled
    }, cancellationToken);

    return Results.Ok(new
    {
        errorLoggingEnabled = true,
        interactionLoggingEnabled = dailyLog.InteractionEnabled,
        note = "The interaction logging switch is currently runtime-only and resets to appsettings on service restart."
    });
}).RequireAuthorization("Admin");

app.MapGet("/api/v1/admin/logs/{category}/{date}", async (
    string category,
    string date,
    CancellationToken cancellationToken) =>
{
    if (!DateOnly.TryParseExact(date, "yyyy-MM-dd", out var parsedDate))
        return Results.BadRequest(new { error = "date must use yyyy-MM-dd." });

    var maxBytes = Math.Clamp(
        builder.Configuration.GetValue<int?>(
            $"{SigningServiceOptions.SectionName}:Logging:MaxReadBytes") ?? 2 * 1024 * 1024,
        1024, 16 * 1024 * 1024);

    try
    {
        var content = await dailyLog.ReadAsync(category, parsedDate, maxBytes, cancellationToken);
        return Results.Text(content, "application/x-ndjson");
    }
    catch (ArgumentOutOfRangeException)
    {
        return Results.BadRequest(new { error = "Unsupported log category." });
    }
    catch (InvalidOperationException exception)
    {
        return Results.Problem(title: exception.Message, statusCode: StatusCodes.Status413PayloadTooLarge);
    }
}).RequireAuthorization("Admin");

await dailyLog.ServiceAsync("SERVICE_STARTED", new
{
    processIdentity = WindowsIdentity.GetCurrent().Name,
    machineName = Environment.MachineName,
    sessionId = Process.GetCurrentProcess().SessionId,
    httpsPort = serviceOptions.Https.Port,
    pkiRootCaThumbprint = pkiResult.RootCaCertificate.Thumbprint,
    pkiIssuingCaThumbprint = pkiResult.IssuingCaCertificate.Thumbprint,
    serverCertificateThumbprint = pkiLifecycleManager.CurrentServerCertificate.Thumbprint,
    rootCaCreated = pkiResult.RootCaCreated,
    issuingCaCreated = pkiResult.IssuingCaCreated,
    serverCertificateCreated = pkiResult.ServerCertificateCreated
});

app.Lifetime.ApplicationStopping.Register(() =>
{
    _ = dailyLog.ServiceAsync("SERVICE_STOPPING", new { machineName = Environment.MachineName });
});

await app.RunAsync();

public sealed record LoggingUpdateRequest(bool InteractionLoggingEnabled);
public sealed record CreateEnrollmentInvitationRequest(int LifetimeMinutes = 15);
public sealed record FirstAdminBootstrapRequest(
    string BootstrapToken, string RequestId, string DisplayName, string CsrPem);
public sealed record CompleteEnrollmentRequest(string InvitationToken, string CsrPem);

public sealed record RenewClientCertificateRequest(string CsrPem);
