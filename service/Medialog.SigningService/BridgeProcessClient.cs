using System.Diagnostics;
using System.ComponentModel;
using System.Security.Principal;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Medialog.SigningService;

public sealed class BridgeProcessClient(IConfiguration configuration)
{
    public async Task<JsonObject> InvokeAsync(JsonObject request, CancellationToken cancellationToken)
    {
        var configuredPath = configuration[$"{SigningServiceOptions.SectionName}:Bridge:ExecutablePath"];
        if (string.IsNullOrWhiteSpace(configuredPath))
            throw new InvalidOperationException("Native Bridge executable path is not configured.");

        var executable = Path.IsPathRooted(configuredPath)
            ? configuredPath
            : Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, configuredPath));

        if (!File.Exists(executable))
            throw new FileNotFoundException("Native CryptoPro Bridge executable was not found.", executable);

        var timeoutSeconds = Math.Clamp(
            configuration.GetValue<int?>($"{SigningServiceOptions.SectionName}:Bridge:TimeoutSeconds") ?? 90,
            1, 600);

        using var process = new Process
        {
            StartInfo = new ProcessStartInfo
            {
                FileName = executable,
                WorkingDirectory = Path.GetDirectoryName(executable)!,
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardInput = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                StandardInputEncoding = new UTF8Encoding(false),
                StandardOutputEncoding = new UTF8Encoding(false),
                StandardErrorEncoding = new UTF8Encoding(false)
            }
        };

        try
        {
            if (!process.Start())
                throw new InvalidOperationException("Windows returned false while starting Native Bridge.");
        }
        catch (Win32Exception exception)
        {
            var identity = WindowsIdentity.GetCurrent().Name;
            throw new InvalidOperationException(
                $"Windows could not start Native Bridge. Win32Error={exception.NativeErrorCode}; " +
                $"Message={exception.Message}; Executable='{executable}'; Identity='{identity}'. " +
                "Check the x64 CAdES Runtime DLLs, MSVC runtime and service-account access.",
                exception);
        }

        var stdoutTask = ReadBoundedAsync(process.StandardOutput, 8 * 1024 * 1024, cancellationToken);
        var stderrTask = ReadBoundedAsync(process.StandardError, 256 * 1024, cancellationToken);

        try
        {
            await process.StandardInput.WriteLineAsync(request.ToJsonString());
            await process.StandardInput.FlushAsync(cancellationToken);
            process.StandardInput.Close();

            using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeout.CancelAfter(TimeSpan.FromSeconds(timeoutSeconds));
            await Task.WhenAll(
                process.WaitForExitAsync(timeout.Token),
                stdoutTask,
                stderrTask).WaitAsync(timeout.Token);

            var stdout = await stdoutTask;
            var stderr = await stderrTask;
            if (string.IsNullOrWhiteSpace(stdout))
                throw new InvalidOperationException(
                    $"Native Bridge exited without a response. ExitCode={process.ExitCode} " +
                    $"(0x{unchecked((uint)process.ExitCode):X8}); stderr='{stderr.Trim()}'; " +
                    $"Executable='{executable}'. A loader exit code such as 0xC0000135 usually indicates a missing DLL.");

            var response = JsonNode.Parse(stdout) as JsonObject
                ?? throw new InvalidOperationException("Native Bridge response is not a JSON object.");

            if (response["ok"]?.GetValue<bool>() != true)
            {
                var code = response["error"]?["code"]?.GetValue<string>() ?? "BRIDGE_OPERATION_FAILED";
                var message = response["error"]?["message"]?.GetValue<string>() ?? "Native Bridge operation failed.";
                throw new BridgeOperationException(code, message);
            }

            return response["data"] as JsonObject ?? new JsonObject();
        }
        catch (OperationCanceledException)
        {
            try { if (!process.HasExited) process.Kill(entireProcessTree: true); } catch { }
            throw;
        }
        finally
        {
            try { if (!process.HasExited) process.Kill(entireProcessTree: true); } catch { }
        }
    }

    private static async Task<string> ReadBoundedAsync(
        StreamReader reader,
        int maxCharacters,
        CancellationToken cancellationToken)
    {
        var buffer = new char[8192];
        var output = new StringBuilder();
        while (true)
        {
            var count = await reader.ReadAsync(buffer.AsMemory(), cancellationToken);
            if (count == 0) break;
            if (output.Length + count > maxCharacters)
                throw new InvalidOperationException("Native Bridge output exceeded the configured safety limit.");
            output.Append(buffer, 0, count);
        }
        return output.ToString();
    }
}

public sealed class BridgeOperationException(string code, string message) : Exception(message)
{
    public string Code { get; } = code;
}
