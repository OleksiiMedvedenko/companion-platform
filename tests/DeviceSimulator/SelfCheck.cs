using System.Text.Json;

// Drives the real Host process through the operator API, as Studio does.
internal sealed class SelfCheck(RunFolder run, SimulatedRobot robot, OperatorClient operators, CancellationToken token)
{
    internal async Task RunAsync()
    {
        var session = await Connected(null);
        Check((await Overview()).GetProperty("simulated").GetBoolean(), "Status is marked as simulated");
        Check((await Overview()).GetProperty("capabilities").EnumerateArray().Where(c => c.GetProperty("advertised").GetBoolean())
            .Select(c => c.GetProperty("name").GetString()).SequenceEqual(["headTouch", "camera", "motion", "idleMotion"]), "Advertised capabilities");
        await Refused("capability/headTouch/enable", session, "disarmed");
        await Refused("capability/speaker/enable", session, "notAdvertised");
        await Arm(session);
        await Task.Delay(300, token);
        Check(await State("headTouch") == "off" && await State("camera") == "off", "Arm enables nothing");

        await Enable("headTouch", session);
        var reactions = robot.Reactions;
        robot.TouchHead(2);
        await Until(async () => (await Overview()).GetProperty("headTouch").GetProperty("count").GetInt64() == 1, "Head touch counted");
        Check((await Overview()).GetProperty("headTouch").GetProperty("lastZone").GetInt32() == 2, "Head touch zone");
        await Until(() => Task.FromResult(robot.Mood == 54), "The petting reported by the robot lifts the mood");
        Check(await State("camera") == "off", "Touch enables nothing");
        await Task.Delay(500, token);
        Check(robot.Reactions == reactions, "The robot keeps its own face for a head touch");
        await Accepted("capability/headTouch/disable", session);
        await Reaches("headTouch", "off");
        Console.WriteLine("PASS connect, arm, head touch, disable");

        await Head(session);
        await Scene(session);
        await Stick(session);

        await Camera(session);
        await Photo(session);
        CheckImage(await operators.Snapshot(session, token), robot.Photos);
        Check(await operators.Snapshot(Guid.NewGuid(), token) is null, "Snapshot needs the exact session");
        Console.WriteLine("PASS photo matches the test card pixel by pixel");

        await View(session);
        await Camera(session);

        robot.Fault = SimulatedFault.SlowCamera;
        await Accepted("camera/capture", session);
        await Result("running");
        Check(await operators.Snapshot(session, token) is null, "A new photo drops the previous one");
        await Refused("camera/capture", session, "busy");
        await Task.Delay(1000, token);
        await Accepted("stop", session);
        await Until(async () => !(await Overview()).GetProperty("armed").GetBoolean() && await State("camera") == "off", "Stop during a slow photo");
        Check(await operators.Snapshot(session, token) is null && (await Last()).GetProperty("reason").GetString() == "stop", "Stopped photo is discarded");
        Console.WriteLine("PASS slow camera and Stop during transfer");

        await Arm(session);
        await Camera(session);
        robot.Fault = SimulatedFault.CameraFailure;
        await Accepted("camera/capture", session);
        await Reaches("camera", "fault");
        await Refused("capability/camera/enable", session, "faulted");
        await Accepted("capability/camera/recover", session);
        await Reaches("camera", "off");
        await Camera(session);
        await Photo(session);
        Console.WriteLine("PASS camera failure, recovery, next photo");

        robot.Fault = SimulatedFault.LostReply;
        await Accepted("camera/capture", session);
        await Until(async () => await State("camera") == "off" && (await Last()).GetProperty("result").GetString() == "noAck", "Lost reply revokes the permission", 6000);
        Check(await operators.Snapshot(session, token) is null, "Unconfirmed photo is discarded");
        await Camera(session);
        Console.WriteLine("PASS lost reply is uncertain, revoked and never repeated");

        robot.Fault = SimulatedFault.Disconnect;
        await Accepted("camera/capture", session);
        var next = await Connected(session);
        Check(await State("camera") == "off" && !(await Overview()).GetProperty("armed").GetBoolean() && await operators.Snapshot(next, token) is null,
            "Reconnect starts disabled");
        await Refused("capability/camera/enable", session, "sessionChanged");
        Console.WriteLine("PASS disconnect during transfer and clean reconnect");

        await Arm(next);
        await Camera(next);
        robot.Fault = SimulatedFault.CameraLocked;
        await Accepted("camera/capture", next);
        await Reaches("camera", "fault");
        await Accepted("capability/camera/recover", next);
        await Until(async () => (await Last()).GetProperty("reason").GetString() == "busy", "Recovery of a locked camera is refused");
        Check(await State("camera") == "fault", "A locked camera keeps its fault");
        Console.WriteLine("PASS locked camera stays off until a restart");

        Check(Directory.EnumerateFiles(run.Path, "*", SearchOption.AllDirectories).Select(Path.GetFileName).Order()
            .SequenceEqual(["gateway.json", "gateway.pfx", "operator.json"]), "No image or log in the run folder");
        Console.WriteLine("PASS no image written to the run folder");
    }

    private async Task Head(Guid session)
    {
        await Refused("motion/center", session, "off");
        await Enable("motion", session);
        foreach (var move in new[] { "left", "right", "nod", "shake", "center" })
        {
            await Accepted("motion/" + move, session);
            await Moved("completed", null);
        }
        await Accepted("capability/motion/disable", session);
        await Reaches("motion", "off");
        await Reaches("idleMotion", "on"); // came with the arm
        await Refused("motion/left", session, "off");
        foreach (var gesture in new[] { "nod", "shake" })
        {
            await Accepted("motion/" + gesture, session);
            await Until(() => Task.FromResult(robot.Gesture == gesture), $"Gesture {gesture}");
            await Moved("completed", null);
        }
        await Until(() => Task.FromResult(robot.Looks >= 2), "Companion looks around by itself");
        await Accepted("capability/idleMotion/disable", session);
        await Reaches("idleMotion", "off");
        var looks = robot.Looks;
        await Task.Delay(500, token);
        Check(robot.Looks == looks, "Disabled looks stay off");
        await Enable("motion", session);
        await Enable("idleMotion", session);
        await Accepted("motion/left", session);
        await Moved("running", null);
        await Accepted("stop", session);
        await Moved("canceled", "stop");
        await Reaches("idleMotion", "off");
        looks = robot.Looks;
        await Task.Delay(500, token);
        Check(robot.Looks == looks, "Stop also ends the looks");
        await Arm(session);
        await Reaches("idleMotion", "on");
        Check(await State("motion") == "off", "Arm brings back the looks, not named moves");
        Console.WriteLine("PASS head moves, looks by itself, Stop during a move");
    }

    private async Task Scene(Guid session)
    {
        await Look("look/soft/FF9AC6", "soft FF9AC6");
        await Look("look/pixel/63D9FF", "pixel 63D9FF");
        Check(await operators.Post("talk-on", session, token) is "refused", "The mouth needs the conversation faces");
        Check(await operators.Post("dialog-on", session, token) is null, "Conversation faces");
        Check(await operators.Post("talk-on", session, token) is null, "Voice of the PC");
        await Until(() => Task.FromResult(robot.Face.EndsWith("neutral talking", StringComparison.Ordinal)), "Mouth moves");
        await Reports(true);
        Check(await operators.Post("talk-off", session, token) is null, "End of the voice");
        await Look(null, "pixel 63D9FF");
        await Reports(false);
        Check(await operators.Post("talk-on", session, token) is null, "Voice of the PC again");
        await Reports(true);
        await Look(null, "pixel 63D9FF"); // nobody repeats it
        await Replies(session);
        Console.WriteLine("PASS look, mouth with the voice, state report");

        async Task Look(string? action, string face)
        {
            if (action is not null) Check(await operators.Post(action, session, token) is null, action);
            await Until(() => Task.FromResult(robot.Face == face), $"Face {face}, got {robot.Face}", 8000);
        }
        Task Reports(bool talking) => Until(async () => (await operators.Physical(token))?.GetProperty("robot") is { ValueKind: JsonValueKind.Object } report &&
            report.GetProperty("talking").GetBoolean() == talking, $"Robot reports talking {talking}");
    }

    // A quick talk: the face of the newest reply waits for the one before, those between are dropped.
    private async Task Replies(Guid session)
    {
        await Until(async () => (await operators.Physical(token))!.Value.GetProperty("expressionReady").GetBoolean(), "Ready for a face", 8000);
        var shown = robot.Reactions;
        var first = await operators.Chat(token);
        await Until(() => Task.FromResult(robot.Reactions == shown + 1 && robot.LastReaction == first), "Face of the first reply");
        await operators.Chat(token);
        var newest = await operators.Chat(token);
        await Until(() => Task.FromResult(robot.LastReaction == newest), "Face of the newest reply", 8000);
        Check(robot.Reactions == shown + 2, "The reply between has no face");
        await operators.Chat(token);
        Check(await operators.Post("dialog-off", session, token) is null, "Conversation faces off");
        await Task.Delay(5500, token);
        Check(robot.Reactions == shown + 2, "No waiting face after the switch is off");
    }

    private async Task Stick(Guid session)
    {
        await Hold();
        await Until(async () => (await operators.Physical(token))?.GetProperty("robot") is { ValueKind: JsonValueKind.Object } report &&
            report.GetProperty("move").GetString() == "none", "The head rests after the last push");
        await Hold();
        await Accepted("stop", session);
        Check(await operators.Post("stick/160/100", session, token) is "refused", "No joystick after Stop");
        await Until(async () => !(await Overview()).GetProperty("armed").GetBoolean(), "Stopped");
        await Arm(session);
        Console.WriteLine("PASS joystick, rests by itself, Stop");

        Task Hold() => Until(async () =>
        {
            Check(await operators.Post("stick/160/100", session, token) is null, "Joystick push");
            return (await operators.Physical(token))?.GetProperty("robot") is { ValueKind: JsonValueKind.Object } report && report.GetProperty("move").GetString() == "steer";
        }, "Robot reports the joystick", 8000);
    }

    private async Task View(Guid session)
    {
        await Accepted("capability/camera/disable", session);
        await Accepted("camera/view/start", session);
        var last = 0u;
        await Pictures(5);
        await Refused("camera/capture", session, "busy");
        // The head moves while the pictures go on.
        await Until(async () =>
        {
            Check(await operators.Post("stick/160/100", session, token) is null, "Joystick push during the view");
            await Pictures(1);
            return (await operators.Physical(token))?.GetProperty("robot") is { ValueKind: JsonValueKind.Object } report && report.GetProperty("move").GetString() == "steer";
        }, "The head moves during the view", 8000);
        await Accepted("camera/view/stop", session);
        await Reaches("camera", "off");
        Check(await operators.Picture(session, 0, token) is null, "No picture after the end");
        // The old connection has to close first, then the view comes back.
        last = 0;
        await Accepted("camera/view/start", session);
        await Until(async () => await operators.Picture(session, last, token) is not null, "The view starts again", 15_000);
        await Until(async () => (await Overview()).GetProperty("camera").GetProperty("view").GetString() == "off", "Nobody looks", 8000);
        Check((await Overview()).GetProperty("camera").GetProperty("viewReason").GetString() == "notWatched", "The reason");
        await Reaches("camera", "off");
        Console.WriteLine("PASS live view during a move, its end, and the end without anyone looking");

        async Task Pictures(int count)
        {
            for (var tries = 0; count > 0; tries++)
            {
                Check(tries < 20, "Pictures arrive");
                if (await operators.Picture(session, last, token) is not { } picture) continue;
                Check(picture.Number > last && TestCard.Live.Any(live => live.AsSpan().SequenceEqual(picture.Jpeg)), "A whole and newer picture");
                (last, count) = (picture.Number, count - 1);
            }
        }
    }

    private Task Moved(string result, string? reason) => Until(async () =>
        (await Capability("motion")).GetProperty("lastResult") is var last && last.GetProperty("result").GetString() == result &&
        last.GetProperty("reason").GetString() == reason, $"Head move {result}");

    private async Task<Guid> Connected(Guid? previous)
    {
        await Until(async () => await operators.Overview(token) is { } overview && overview.GetProperty("connected").GetBoolean() &&
            overview.GetProperty("sessionId").GetGuid() != previous, "Robot connected", 15_000);
        return (await Overview()).GetProperty("sessionId").GetGuid();
    }

    private async Task Arm(Guid session)
    {
        await Until(async () => await operators.Post("arm", session, token) is null, "Arm accepted");
        await Until(async () => (await Overview()).GetProperty("armed").GetBoolean(), "Armed");
    }

    private async Task Enable(string name, Guid session)
    {
        await Accepted($"capability/{name}/enable", session);
        await Reaches(name, "on");
    }

    private async Task Camera(Guid session)
    {
        await Enable("camera", session);
        await Until(async () => (await Overview()).GetProperty("camera").GetProperty("mediaConnected").GetBoolean(), "Media connected");
    }

    private async Task Photo(Guid session)
    {
        await Accepted("camera/capture", session);
        await Result("completed");
        Check((await Overview()).GetProperty("camera").GetProperty("snapshotId").GetGuid() == (await Last()).GetProperty("id").GetGuid(), "Snapshot belongs to the request");
    }

    private static void CheckImage(byte[]? bmp, int number)
    {
        Check(bmp is { Length: 230_454 } && bmp[0] == 'B' && bmp[1] == 'M', "Bitmap size");
        for (var y = 0; y < TestCard.Height; y++)
            for (var x = 0; x < TestCard.Width; x++)
            {
                var (r, g, b) = TestCard.Pixel(x, y, number);
                var at = 54 + ((TestCard.Height - 1 - y) * TestCard.Width + x) * 3;
                Check(bmp![at] == b && bmp[at + 1] == g && bmp[at + 2] == r, $"Pixel {x},{y}");
            }
    }

    private async Task<JsonElement> Overview() => await operators.Overview(token) ?? throw new InvalidOperationException("Host is not answering");
    private async Task<JsonElement> Capability(string name) =>
        (await Overview()).GetProperty("capabilities").EnumerateArray().Single(c => c.GetProperty("name").GetString() == name);
    private async Task<string?> State(string name) => (await Capability(name)).GetProperty("state").GetString();
    private async Task<JsonElement> Last() => (await Capability("camera")).GetProperty("lastResult");
    private Task Reaches(string name, string state) => Until(async () => await State(name) == state, $"{name} becomes {state}");
    private Task Result(string result) => Until(async () => (await Last()).GetProperty("result").GetString() == result, $"Photo {result}");

    // A request can fall between two heartbeats, so "notReady" is worth one more try.
    private async Task Accepted(string action, Guid session)
    {
        string? reason = null;
        for (var attempt = 0; attempt < 50 && (reason = await operators.Post(action, session, token)) == "notReady"; attempt++) await Task.Delay(50, token);
        Check(reason is null, $"{action} accepted, got {reason}");
    }

    private async Task Refused(string action, Guid session, string expected)
    {
        var reason = await operators.Post(action, session, token);
        Check(reason == expected, $"{action} refused with {expected}, got {reason ?? "accepted"}");
    }

    private async Task Until(Func<Task<bool>> condition, string name, int milliseconds = 5000)
    {
        for (var waited = 0; waited < milliseconds; waited += 25) { if (await condition()) return; await Task.Delay(25, token); }
        throw new InvalidOperationException(name);
    }

    private static void Check(bool condition, string name) { if (!condition) throw new InvalidOperationException(name); }
}
