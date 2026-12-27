using System.Diagnostics;

// Host or Studio started by this tool. Only these processes are ever stopped.
internal sealed class ChildProcess : IDisposable
{
    private readonly Process _process;
    private readonly Queue<string> _tail = new();

    private ChildProcess(string file, string[] arguments, string folder, IReadOnlyDictionary<string, string> environment, bool voices = false)
    {
        var start = new ProcessStartInfo(file, arguments)
        { WorkingDirectory = folder, UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true, RedirectStandardInput = true };
        // Never inherit the owner's real gateway or provider configuration. Voices only on request.
        foreach (var name in start.Environment.Keys.Where(name => name.StartsWith("COMPANION_", StringComparison.OrdinalIgnoreCase) && !(voices && IsVoice(name)) ||
            name.StartsWith("Ai__", StringComparison.OrdinalIgnoreCase) || name.StartsWith("ASPNETCORE_", StringComparison.OrdinalIgnoreCase) ||
            name.StartsWith("Kestrel__", StringComparison.OrdinalIgnoreCase)).ToArray())
            start.Environment.Remove(name);
        foreach (var (name, value) in environment) start.Environment[name] = value;
        _process = Process.Start(start) ?? throw new InvalidOperationException($"{file} did not start.");
        _process.StandardInput.Close();
        _process.OutputDataReceived += (_, line) => Remember(line.Data);
        _process.ErrorDataReceived += (_, line) => Remember(line.Data);
        _process.BeginOutputReadLine();
        _process.BeginErrorReadLine();
    }

    private static bool IsVoice(string name) => name.StartsWith("COMPANION_PIPER_", StringComparison.OrdinalIgnoreCase) ||
        name.Equals("COMPANION_HOLOS_DATA", StringComparison.OrdinalIgnoreCase);

    internal static ChildProcess Host(RunFolder run, bool voices) => new("dotnet", [Path.Combine(AppContext.BaseDirectory, "Companion.Host.dll")],
        AppContext.BaseDirectory, new Dictionary<string, string>
        {
            ["COMPANION_DEVICE_GATEWAY_CONFIG"] = run.GatewayConfig, ["ASPNETCORE_ENVIRONMENT"] = "Development",
            ["DOTNET_ENVIRONMENT"] = "Development", ["Ai__Provider"] = "fake"
        }, voices);

    internal static ChildProcess Studio(RunFolder run, string web) => new("node", [Path.Combine("node_modules", "vite", "bin", "vite.js")], web,
        new Dictionary<string, string> { ["COMPANION_STUDIO_OPERATOR_CONFIG"] = run.OperatorConfig });

    internal bool HasExited => _process.HasExited;
    internal string Tail { get { lock (_tail) { return string.Join(Environment.NewLine, _tail); } } }

    private void Remember(string? line)
    {
        if (line is null) return;
        lock (_tail)
        {
            if (_tail.Count == 20) _tail.Dequeue();
            _tail.Enqueue(line);
        }
    }

    public void Dispose()
    {
        try
        {
            if (!_process.HasExited) _process.Kill(entireProcessTree: true);
            _process.WaitForExit(5000);
        }
        catch (InvalidOperationException) { }
        _process.Dispose();
    }
}
