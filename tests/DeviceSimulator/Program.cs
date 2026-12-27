using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;

const string Help = """
    Companion robot simulator. No hardware, LAN, real credentials or OS trust store.

      dotnet run --project tests/DeviceSimulator -c Release            Host, simulated robot and Studio
      dotnet run --project tests/DeviceSimulator -c Release -- --no-studio
      dotnet run --project tests/DeviceSimulator -c Release -- --check  automatic end-to-end check
      --voices          keep the voice settings of the calling script
      --camera-locked   start with key R already pressed
      --default-ports   with --check: use 5080 and 5081 instead of free ports
    """;

if (args.Except(["--no-studio", "--check", "--default-ports", "--camera-locked", "--voices"]).Any()) { Console.WriteLine(Help); return 2; }
var check = args.Contains("--check");
var defaults = !check || args.Contains("--default-ports");
var studio = !check && !args.Contains("--no-studio");
var repository = Ancestors(Environment.CurrentDirectory).Concat(Ancestors(AppContext.BaseDirectory))
    .FirstOrDefault(folder => File.Exists(Path.Combine(folder.FullName, "Companion.slnx")));
if (repository?.Parent is null) { Console.WriteLine("Run this from the companion-platform folder."); return 2; }
var temp = Directory.CreateDirectory(Path.Combine(repository.Parent.FullName, "KoKo-Temp")).FullName;
var web = Path.Combine(repository.FullName, "src", "Companion.Web");
if (studio && !File.Exists(Path.Combine(web, "node_modules", "vite", "bin", "vite.js")))
{ Console.WriteLine("Studio is not installed. Run npm ci in src/Companion.Web, or add --no-studio."); return 2; }

int[] ports = defaults ? [5080, 5081] : FreePorts();
foreach (var port in studio ? [.. ports, 5173] : ports)
    if (!IsFree(port))
    {
        Console.WriteLine($"Port {port} is in use, probably by a running Companion. Close it first. Nothing was changed.");
        return 3;
    }

using var stopping = new CancellationTokenSource();
if (check) stopping.CancelAfter(TimeSpan.FromSeconds(120));
Console.CancelKeyPress += (_, press) => { press.Cancel = true; stopping.Cancel(); };
using var finished = new ManualResetEventSlim();
// Closing the window also stops the child processes and removes the run folder.
using var closing = PosixSignalRegistration.Create(PosixSignal.SIGHUP, signal => { signal.Cancel = true; stopping.Cancel(); finished.Wait(4000); });
try { return await Run(); }
finally { finished.Set(); }

async Task<int> Run()
{
    using var run = new RunFolder(temp, ports[0], ports[1]);
    using var host = ChildProcess.Host(run, !check && args.Contains("--voices"));
    using var operators = new OperatorClient(run);
    try
    {
        for (var attempt = 0; await operators.Overview(stopping.Token) is null; attempt++)
        {
            if (host.HasExited || attempt == 150) throw new InvalidOperationException("The Host did not start." + Environment.NewLine + host.Tail);
            await Task.Delay(200, stopping.Token);
        }
        var robot = new SimulatedRobot(run, text => { if (!check) Console.WriteLine($"  {DateTime.Now:HH:mm:ss}  {text}"); },
            check ? 100 : 6000, check ? 200 : 20_000);
        if (!check && args.Contains("--camera-locked")) robot.Fault = SimulatedFault.CameraLocked;
        var running = robot.RunAsync(stopping.Token);
        if (check)
        {
            await await Task.WhenAny(new SelfCheck(run, robot, operators, stopping.Token).RunAsync(), running);
            Console.WriteLine($"PASS simulator end to end on loopback ports {ports[0]} and {ports[1]}");
        }
        else
        {
            using var page = studio ? ChildProcess.Studio(run, web) : null;
            await await Task.WhenAny(Interact(robot, host, page, run), running);
        }
        await stopping.CancelAsync();
        await running;
        return 0;
    }
    catch (OperationCanceledException) when (stopping.IsCancellationRequested) { return check ? 1 : 0; }
    catch (InvalidOperationException error)
    {
        Console.WriteLine("FAIL " + error.Message);
        await stopping.CancelAsync();
        return 1;
    }
}

async Task Interact(SimulatedRobot robot, ChildProcess host, ChildProcess? page, RunFolder run)
{
    Console.WriteLine();
    Console.WriteLine("SIMULATED ROBOT. The real robot is not involved.");
    Console.WriteLine(page is null ? "Studio was not started." : "Open http://127.0.0.1:5173 in the browser. Keep this window open, the keys work here.");
    if (page is null) Console.WriteLine($"Studio configuration for this run: COMPANION_STUDIO_OPERATOR_CONFIG={run.OperatorConfig}");
    Console.WriteLine("""
        Keys:  1 2 3  touch the head, zone 1, 2 or 3
               S      next photo is slow          F  next photo fails
               R      camera locks at the next photo until the simulator is restarted
               D      connection breaks in the next photo
               L      next reply is lost          N  back to normal
               Q      quit and remove all temporary data
        """);
    while (!stopping.IsCancellationRequested)
    {
        if (host.HasExited || page?.HasExited == true)
            throw new InvalidOperationException((host.HasExited ? "The Host" : "Studio") + " stopped." + Environment.NewLine + (host.HasExited ? host : page!).Tail);
        if (Console.IsInputRedirected || !Console.KeyAvailable) { await Task.Delay(50, stopping.Token); continue; }
        var key = char.ToUpperInvariant(Console.ReadKey(true).KeyChar);
        if (key == 'Q') return;
        if (key is >= '1' and <= '3') { robot.TouchHead(key - '0'); continue; }
        SimulatedFault? fault = key switch
        {
            'S' => SimulatedFault.SlowCamera, 'F' => SimulatedFault.CameraFailure, 'R' => SimulatedFault.CameraLocked, 'D' => SimulatedFault.Disconnect,
            'L' => SimulatedFault.LostReply, 'N' => SimulatedFault.None, _ => null
        };
        if (fault is null) continue;
        robot.Fault = fault.Value;
        Console.WriteLine($"  Next: {fault}");
    }
}

static IEnumerable<DirectoryInfo> Ancestors(string start)
{
    for (var folder = new DirectoryInfo(start); folder is not null; folder = folder.Parent) yield return folder;
}

static bool IsFree(int port)
{
    try
    {
        using var listener = new TcpListener(IPAddress.Loopback, port) { ExclusiveAddressUse = true };
        listener.Start();
        return true;
    }
    catch (SocketException) { return false; }
}

static int[] FreePorts()
{
    using var first = new TcpListener(IPAddress.Loopback, 0);
    using var second = new TcpListener(IPAddress.Loopback, 0);
    first.Start();
    second.Start();
    return [((IPEndPoint)first.LocalEndpoint).Port, ((IPEndPoint)second.LocalEndpoint).Port];
}
