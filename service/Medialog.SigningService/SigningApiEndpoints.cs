using System.Text.Json.Nodes;
using Medialog.SigningService;
using Microsoft.AspNetCore.Mvc;

namespace Medialog.SigningService;

public static class SigningApiEndpoints
{
    private const long MaxDocumentBytes = 32L * 1024 * 1024;
    private const long MaxRequestBytes = MaxDocumentBytes * 2 + 1024 * 1024;

    public static IEndpointRouteBuilder MapSigningApi(this IEndpointRouteBuilder endpoints)
    {
        var group = endpoints.MapGroup("/api/v1/signatures")
            .RequireAuthorization("SigningOperator")
            .WithMetadata(new RequestSizeLimitAttribute(MaxRequestBytes));

        group.MapPost("/detached", (HttpContext context, BridgeProcessClient bridge, DailyJsonLog log, CancellationToken ct) =>
            SignAsync(context, bridge, log, detached: true, ct));

        group.MapPost("/attached", (HttpContext context, BridgeProcessClient bridge, DailyJsonLog log, CancellationToken ct) =>
            SignAsync(context, bridge, log, detached: false, ct));

        group.MapPost("/verify/detached", (HttpContext context, BridgeProcessClient bridge, DailyJsonLog log, CancellationToken ct) =>
            VerifyAsync(context, bridge, log, detached: true, ct));

        group.MapPost("/verify/attached", (HttpContext context, BridgeProcessClient bridge, DailyJsonLog log, CancellationToken ct) =>
            VerifyAsync(context, bridge, log, detached: false, ct));

        return endpoints;
    }

    private static async Task<IResult> SignAsync(
        HttpContext context,
        BridgeProcessClient bridge,
        DailyJsonLog log,
        bool detached,
        CancellationToken cancellationToken)
    {
        IFormCollection form;
        try { form = await context.Request.ReadFormAsync(cancellationToken); }
        catch (InvalidDataException) { return Results.BadRequest(new { code = "INVALID_MULTIPART", message = "A valid multipart/form-data request is required." }); }

        var document = form.Files.GetFile("document");
        var thumbprint = form["thumbprint"].ToString();
        var profile = form["profile"].ToString();
        var tspUrl = form["tspUrl"].ToString();

        if (document is null || document.Length == 0 || document.Length > MaxDocumentBytes)
            return Results.BadRequest(new { code = "INVALID_DOCUMENT", message = "document is required and must be between 1 byte and 32 MiB." });
        if (string.IsNullOrWhiteSpace(thumbprint) || thumbprint.Length > 128)
            return Results.BadRequest(new { code = "INVALID_THUMBPRINT", message = "A certificate thumbprint is required." });
        if (profile.Length > 64 || tspUrl.Length > 2048)
            return Results.BadRequest(new { code = "INVALID_OPTIONS", message = "Signing options exceed their allowed length." });

        var operationId = context.TraceIdentifier;
        var work = CreateWorkDirectory();
        var inputPath = Path.Combine(work, "document.bin");
        var outputPath = Path.Combine(work, detached ? "signature.p7s" : "signed.p7m");
        try
        {
            await CopyUploadAsync(document, inputPath, cancellationToken);
            var request = new JsonObject
            {
                ["action"] = detached ? "sign-detached" : "sign-attached",
                ["inputPath"] = inputPath,
                ["outputPath"] = outputPath,
                ["thumbprint"] = thumbprint,
                ["profile"] = string.IsNullOrWhiteSpace(profile) ? "CAdES-BES" : profile
            };
            if (!string.IsNullOrWhiteSpace(tspUrl)) request["tspUrl"] = tspUrl;

            var result = await bridge.InvokeAsync(request, cancellationToken);
            var signature = await File.ReadAllBytesAsync(outputPath, cancellationToken);
            if (signature.Length == 0)
                throw new InvalidOperationException("Native Bridge produced an empty signature artifact.");

            await log.ServiceAsync("SIGNATURE_CREATED", new
            {
                operationId,
                detached,
                profile = result["signatureFormat"]?.GetValue<string>() ?? profile,
                certificateThumbprint = thumbprint,
                inputBytes = document.Length,
                outputBytes = signature.Length
            }, cancellationToken);

            context.Response.Headers["X-Medialog-Operation-Id"] = operationId;
            context.Response.Headers["X-Medialog-Signature-Format"] =
                result["signatureFormat"]?.GetValue<string>() ?? "unknown";
            context.Response.Headers["X-Medialog-Detached"] = detached ? "true" : "false";
            return Results.File(signature,
                detached ? "application/pkcs7-signature" : "application/pkcs7-mime",
                detached ? "signature.p7s" : "signed.p7m");
        }
        catch (BridgeOperationException exception)
        {
            await log.ErrorAsync("SIGNATURE_OPERATION_FAILED", exception.Code, operationId,
                context.User.FindFirst("client_thumbprint")?.Value, CancellationToken.None);
            return Results.Problem(title: "Signature operation failed.", detail: exception.Code,
                statusCode: StatusCodes.Status422UnprocessableEntity);
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
            await log.ServiceAsync("SIGNATURE_OPERATION_CANCELLED", new { operationId, detached }, CancellationToken.None);
            throw;
        }
        catch (Exception exception)
        {
            await log.ErrorAsync("SIGNATURE_OPERATION_FAILED", exception.GetType().FullName ?? "Exception",
                operationId, context.User.FindFirst("client_thumbprint")?.Value, CancellationToken.None);
            return Results.Problem(title: "Signing Service could not complete the signature operation.",
                statusCode: StatusCodes.Status500InternalServerError);
        }
        finally { TryDeleteDirectory(work); }
    }

    private static async Task<IResult> VerifyAsync(
        HttpContext context,
        BridgeProcessClient bridge,
        DailyJsonLog log,
        bool detached,
        CancellationToken cancellationToken)
    {
        IFormCollection form;
        try { form = await context.Request.ReadFormAsync(cancellationToken); }
        catch (InvalidDataException) { return Results.BadRequest(new { code = "INVALID_MULTIPART", message = "A valid multipart/form-data request is required." }); }

        var signature = form.Files.GetFile("signature");
        var document = detached ? form.Files.GetFile("document") : null;
        var profile = form["profile"].ToString();

        if (signature is null || signature.Length == 0 || signature.Length > MaxDocumentBytes)
            return Results.BadRequest(new { code = "INVALID_SIGNATURE", message = "signature is required and must be between 1 byte and 32 MiB." });
        if (detached && (document is null || document.Length == 0 || document.Length > MaxDocumentBytes))
            return Results.BadRequest(new { code = "INVALID_DOCUMENT", message = "document is required for detached verification." });
        if (profile.Length > 64)
            return Results.BadRequest(new { code = "INVALID_PROFILE", message = "profile exceeds its allowed length." });

        var operationId = context.TraceIdentifier;
        var work = CreateWorkDirectory();
        var signaturePath = Path.Combine(work, "signature.p7s");
        var documentPath = Path.Combine(work, "document.bin");
        try
        {
            await CopyUploadAsync(signature, signaturePath, cancellationToken);
            if (document is not null) await CopyUploadAsync(document, documentPath, cancellationToken);

            var request = new JsonObject
            {
                ["action"] = detached ? "verify-detached" : "verify-attached",
                ["inputPath"] = detached ? documentPath : signaturePath,
                ["signaturePath"] = signaturePath,
                ["profile"] = string.IsNullOrWhiteSpace(profile) ? "CAdES-BES" : profile
            };
            var result = await bridge.InvokeAsync(request, cancellationToken);
            await log.ServiceAsync("SIGNATURE_VERIFIED", new
            {
                operationId,
                detached,
                valid = result["valid"]?.GetValue<bool>() ?? false,
                status = result["status"]?.GetValue<string>() ?? "unknown",
                profile = result["requestedProfile"]?.GetValue<string>() ?? profile
            }, cancellationToken);
            return Results.Ok(new
            {
                operationId,
                detached,
                valid = result["valid"]?.GetValue<bool>() ?? false,
                apiSucceeded = result["apiSucceeded"]?.GetValue<bool>() ?? false,
                requestedProfile = result["requestedProfile"]?.GetValue<string>(),
                statusCode = result["statusCode"]?.DeepClone(),
                status = result["status"]?.GetValue<string>(),
                signerSubject = result["signerSubject"]?.GetValue<string>(),
                signingTime = result["signingTime"]?.GetValue<string>(),
                signatureTimeStampTime = result["signatureTimeStampTime"]?.GetValue<string>()
            });
        }
        catch (BridgeOperationException exception)
        {
            await log.ErrorAsync("SIGNATURE_VERIFICATION_FAILED", exception.Code, operationId,
                context.User.FindFirst("client_thumbprint")?.Value, CancellationToken.None);
            return Results.Problem(title: "Signature verification could not be completed.",
                detail: exception.Code, statusCode: StatusCodes.Status422UnprocessableEntity);
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested)
        {
            await log.ServiceAsync("SIGNATURE_VERIFICATION_CANCELLED", new { operationId, detached }, CancellationToken.None);
            throw;
        }
        catch (Exception exception)
        {
            await log.ErrorAsync("SIGNATURE_VERIFICATION_FAILED", exception.GetType().FullName ?? "Exception",
                operationId, context.User.FindFirst("client_thumbprint")?.Value, CancellationToken.None);
            return Results.Problem(title: "Signing Service could not complete verification.",
                statusCode: StatusCodes.Status500InternalServerError);
        }
        finally { TryDeleteDirectory(work); }
    }

    private static string CreateWorkDirectory()
    {
        var path = Path.Combine(Path.GetTempPath(), "MedialogSigningService", Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(path);
        return path;
    }

    private static async Task CopyUploadAsync(IFormFile upload, string path, CancellationToken cancellationToken)
    {
        await using var target = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None,
            64 * 1024, FileOptions.Asynchronous | FileOptions.SequentialScan);
        await upload.CopyToAsync(target, cancellationToken);
        if (target.Length != upload.Length || target.Length > MaxDocumentBytes)
            throw new InvalidDataException("Uploaded file size does not match the accepted size.");
    }

    private static void TryDeleteDirectory(string path)
    {
        try { if (Directory.Exists(path)) Directory.Delete(path, recursive: true); }
        catch { /* Temporary artifacts are isolated; cleanup failures are handled by OS temp cleanup. */ }
    }
}
