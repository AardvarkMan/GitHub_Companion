using System.Net;
using System.Net.Security;
using System.Net.Sockets;
using System.Security.Authentication;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using System.Text.Json;
using System.Diagnostics;
using System.IO.Pipes;
using GitHubCompanion;

using RSA key = RSA.Create(2048);
var request = new CertificateRequest("CN=github-companion.local", key, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
var names = new SubjectAlternativeNameBuilder();
names.AddDnsName("github-companion.local");
request.CertificateExtensions.Add(names.Build());
using var generated = request.CreateSelfSigned(DateTimeOffset.UtcNow.AddMinutes(-1), DateTimeOffset.UtcNow.AddDays(1));
using var certificate = X509CertificateLoader.LoadPkcs12(generated.Export(X509ContentType.Pfx), null,
    X509KeyStorageFlags.UserKeySet | X509KeyStorageFlags.PersistKeySet);
try
{
const string token = "test-token";
var parsed = HookEventParser.Parse("userPromptSubmitted",
    """{"sessionId":"documented-session","timestamp":1000000,"cwd":"C:\\work","prompt":"private prompt"}""");
if (parsed is null || parsed.Kind != "userPromptSubmitted" || parsed.SessionId != "documented-session" ||
    parsed.Workspace != "work" || JsonSerializer.Serialize(parsed).Contains("private prompt") ||
    JsonSerializer.Serialize(parsed).Contains("C:\\\\work"))
    throw new Exception("Documented prompt payload was not sanitized.");
var identified = HookEventParser.Parse("postToolUse",
    """{"sessionId":"x","timestamp":1000000,"cwd":"C:\\private\\Duplicate-Project\\","toolArgs":"private args","toolResult":"private result"}""");
if (identified?.Workspace != "Duplicate-Projec" ||
    JsonSerializer.Serialize(identified).Contains("private", StringComparison.OrdinalIgnoreCase))
    throw new Exception("Folder basename was not bounded or leaked private fields.");
var unicode = HookEventParser.Parse("sessionStart",
    """{"sessionId":"x","timestamp":1000000,"cwd":"/private/Café 🐱\n","initialPrompt":"secret"}""");
if (unicode?.Workspace != "Caf? ??" || JsonSerializer.Serialize(unicode).Contains("secret"))
    throw new Exception("Unicode and control characters were not safely represented.");
foreach (string cwd in new[] { "/", "C:\\", "C:\\work\\..", "" })
{
    var entry = HookEventParser.Parse("sessionStart", JsonSerializer.Serialize(new { sessionId = "x", timestamp = 1, cwd }));
    if (entry?.Workspace is not null) throw new Exception("A root or unusable path became a folder label.");
}
var notification = HookEventParser.Parse("notification",
    """{"sessionId":"documented-session","timestamp":1000001,"cwd":"C:\\work","hook_event_name":"Notification","notification_type":"permission_prompt","message":"private question"}""");
if (notification is null || notification.Kind != "inputRequested" || notification.Reason != "permission_prompt" ||
    JsonSerializer.Serialize(notification).Contains("private question"))
    throw new Exception("Documented notification payload was not sanitized.");
if (HookEventParser.Parse("notification",
        """{"sessionId":"s","timestamp":1000000,"notification_type":"shell_completed","message":"done"}""") is not null)
    throw new Exception("An ordinary notification was interpreted as a question.");
var subagent = HookEventParser.Parse("agentStop",
    """{"sessionId":"s","timestamp":1000000,"agentId":"subagent","stopReason":"end_turn"}""");
if (subagent is null || !subagent.IsSubagent || subagent.AgentId != "subagent")
    throw new Exception("Subagent identity was not detected.");
var error = HookEventParser.Parse("errorOccurred",
    """{"sessionId":"s","timestamp":1000000,"error":{"message":"private error"},"errorContext":"model_call","recoverable":true}""");
if (error is null || error.Kind != "errorOccurred" || JsonSerializer.Serialize(error).Contains("private error"))
    throw new Exception("Documented error payload was not sanitized.");
try
{
    HookEventParser.Parse("sessionStart", """{"sessionId":"s","timestamp":"2026-01-01T00:00:00Z"}""");
    throw new Exception("Invalid camelCase timestamp accepted.");
}
catch (InvalidDataException) { }
var monitor = new MonitoringState();
const long now = 1_000_000;
if (MonitoringHealth.From(null, now, true).Events != "none" ||
    MonitoringHealth.From(now - 119_999, now, true).Events != "recent" ||
    MonitoringHealth.From(now - 120_000, now, true).Events != "stale" ||
    MonitoringHealth.From(now + 1, now, true).Events != "clock" ||
    MonitoringHealth.From(now - 1000, now, false).Live)
    throw new Exception("Monitoring event freshness or display mode is incorrect.");
var roster = new MonitoringState();
roster.Apply(new MonitorEvent("root", "userPromptSubmitted", now), now);
roster.Apply(new MonitorEvent("root", "preToolUse", now, IsSubagent: true, AgentId: "child"), now);
roster.Apply(new MonitorEvent("other", "inputRequested", now, "permission_prompt"), now);
var observed = roster.Snapshot(now);
if (observed.Working != 2 || observed.Input != 1 || observed.Entries.Count != 3 ||
    observed.Entries[0].Session != observed.Entries[1].Session ||
    observed.Entries[0].IsSubagent || !observed.Entries[1].IsSubagent)
    throw new Exception("Observed root and subagent counts or grouping are wrong.");
int childId = observed.Entries[1].Id;
roster.Apply(new MonitorEvent("root", "postToolUse", now + 1, IsSubagent: true, AgentId: "child"), now + 1);
if (roster.Snapshot(now + 1).Entries[1].Id != childId)
    throw new Exception("An update changed the observed agent alias.");
roster.Apply(new MonitorEvent("root", "agentStop", now + 2, IsSubagent: true, AgentId: "child"), now + 2);
if (roster.Snapshot(now + 2).Working != 1 || roster.Snapshot(now + 2).Entries.Count != 2 ||
    roster.Snapshot(now + 120_002).Entries.Count != 0)
    throw new Exception("Ended or stale agents remained in the roster.");
roster.Apply(new MonitorEvent("other", "sessionEnd", now + 3, "error"), now + 3);
if (roster.Snapshot(now + 3).Entries.Count != 1 || roster.Current(now + 3).Mood != MonitorMood.Error)
    throw new Exception("A terminal error must be shown but excluded from the live roster.");
var growing = new MonitoringState();
growing.Apply(new MonitorEvent("first", "userPromptSubmitted", now), now);
int firstAlias = growing.Snapshot(now).Entries[0].Id;
growing.Apply(new MonitorEvent("second", "userPromptSubmitted", now + 1), now + 1);
growing.Apply(new MonitorEvent("first", "agentStop", now + 2), now + 2);
var refreshed = growing.Snapshot(now + 2);
if (refreshed.Entries.Count != 2 || refreshed.Working != 1 ||
    refreshed.Entries[0].Id != firstAlias || refreshed.Entries[0].Mood != MonitorMood.TurnFinished)
    throw new Exception("New sessions or updates were not reflected with stable identities.");
growing.Apply(new MonitorEvent("first", "sessionEnd", now + 3, "complete"), now + 3);
if (growing.Snapshot(now + 3).Entries.Count != 1 || growing.Snapshot(now + 120_002).Entries.Count != 0)
    throw new Exception("Ended and stale dynamic sessions did not leave the roster.");
var namedMonitor = new MonitoringState();
namedMonitor.Apply(new MonitorEvent("a", "userPromptSubmitted", now, Workspace: "Same"), now);
namedMonitor.Apply(new MonitorEvent("a", "postToolUse", now + 1, IsSubagent: true, AgentId: "child"), now + 1);
namedMonitor.Apply(new MonitorEvent("b", "userPromptSubmitted", now + 2, Workspace: "Same"), now + 2);
var same = namedMonitor.Snapshot(now + 2).Entries;
if (same.Count != 3 || same.Any(entry => entry.Workspace != "Same") || same[0].Session == same[2].Session)
    throw new Exception("Duplicate folder names did not retain distinct aliases or shared child labels.");
namedMonitor.Apply(new MonitorEvent("a", "postToolUse", now + 3, Workspace: "Changed"), now + 3);
namedMonitor.Apply(new MonitorEvent("a", "postToolUse", now + 2, IsSubagent: true, AgentId: "child", Workspace: "Old"), now + 4);
var changed = namedMonitor.Snapshot(now + 4).Entries;
if (changed[0].Workspace != "Changed" || changed[1].Workspace != "Changed" || changed[2].Workspace != "Same")
    throw new Exception("Workspace updates crossed sessions or allowed an older update to win.");
if (namedMonitor.Apply(new MonitorEvent("bad", "userPromptSubmitted", now, Workspace: "secret\\path"), now))
    throw new Exception("An unsanitized path was accepted by the monitor.");
var activity = new MonitoringState();
activity.Apply(new MonitorEvent("root", "sessionStart", now, Workspace: "Project"), now);
activity.Apply(new MonitorEvent("root", "inputRequested", now + 1, "permission_prompt"), now + 1);
activity.Apply(new MonitorEvent("root", "preToolUse", now + 2, IsSubagent: true, AgentId: "child"), now + 2);
activity.Apply(new MonitorEvent("root", "postToolUse", now + 3), now + 3);
var events = activity.History();
if (events.Count != 4 || events[0].Label != "Tool finished" || events[0].Workspace != "Project" ||
    events[1].Label != "Tool started" || !events[1].IsSubagent || events[1].Workspace != "Project" ||
    events[2].Label != "Input requested" || activity.Current(now + 3).Mood != MonitorMood.InputRequested)
    throw new Exception("Observed history lost event type, workspace, identity, or pending input state.");
activity.Apply(new MonitorEvent("root", "agentStop", now), now + 4);
if (activity.History().Count != 4)
    throw new Exception("An ignored out-of-order event was recorded.");
if (activity.Apply(new MonitorEvent("root", "unsupported", now + 5), now + 5) || activity.History().Count != 4)
    throw new Exception("An unsupported event was recorded.");
for (int i = 0; i < 40; i++)
    activity.Apply(new MonitorEvent("root", "postToolUse", now + 10 + i), now + 10 + i);
events = activity.History();
if (events.Count != MonitoringState.HistoryLimit || events[0].Sequence <= events[^1].Sequence ||
    events.Any(entry => entry.Workspace != "Project") || new MonitoringState().History().Count != 0)
    throw new Exception("History retention, ordering, or app-start reset is incorrect.");
var saturated = new MonitoringState();
for (int i = 0; i < 256; i++)
    if (!saturated.Apply(new MonitorEvent($"capacity-{i}", "userPromptSubmitted", now), now))
        throw new Exception("The tracking limit was reached too early.");
if (saturated.Apply(new MonitorEvent("overflow", "userPromptSubmitted", now), now) ||
    !saturated.Snapshot(now).CapacityExceeded || saturated.Snapshot(now).Working != 256)
    throw new Exception("Tracking saturation was not surfaced as partial.");
if (monitor.LastAcceptedMs is not null) throw new Exception("A new monitor reported an event.");
if (!monitor.Apply(new MonitorEvent("a", "userPromptSubmitted", now), now) ||
    monitor.Current(now).Mood != MonitorMood.Working || monitor.LastAcceptedMs != now)
    throw new Exception("Prompt did not start working state.");
monitor.Apply(new MonitorEvent("a", "agentStop", now + 1), now + 1);
if (monitor.Current(now + 2).Mood != MonitorMood.TurnFinished ||
    monitor.Current(now + 10_001).Mood != MonitorMood.Idle ||
    monitor.Current(now + 120_001).Mood != MonitorMood.Unknown)
    throw new Exception("Turn stop, idle, or stale state is incorrect.");
monitor.Apply(new MonitorEvent("a", "preToolUse", now + 2), now + 2);
monitor.Apply(new MonitorEvent("a", "agentStop", now + 3, IsSubagent: true, AgentId: "child"), now + 3);
if (monitor.Current(now + 3).Mood != MonitorMood.Working)
    throw new Exception("Subagent stop changed the parent state.");
monitor.Apply(new MonitorEvent("a", "inputRequested", now + 4, "permission_prompt", true, "child"), now + 4);
if (monitor.Current(now + 4).Mood != MonitorMood.InputRequested)
    throw new Exception("A subagent input request did not take priority.");
monitor.Apply(new MonitorEvent("a", "agentStop", now + 5, IsSubagent: true, AgentId: "child"), now + 5);
if (monitor.Current(now + 5).Mood != MonitorMood.Working)
    throw new Exception("A subagent stop was interpreted as a completed parent turn.");
monitor.Apply(new MonitorEvent("b", "sessionEnd", now + 4, "error"), now + 4);
if (monitor.Current(now + 5).Mood != MonitorMood.Error)
    throw new Exception("Concurrent error did not take priority.");
monitor.Apply(new MonitorEvent("b", "sessionEnd", now + 3, "complete"), now + 5);
if (monitor.Current(now + 5).Mood != MonitorMood.Error)
    throw new Exception("Out-of-order event overwrote a newer state.");
if (monitor.Apply(new MonitorEvent("a", "sessionEnd", now + 6, "unknown"), now + 6))
    throw new Exception("Unsupported terminal reason was accepted.");
monitor.Apply(new MonitorEvent("c", "inputRequested", now + 7, "elicitation_dialog"), now + 7);
monitor.Apply(new MonitorEvent("c", "agentStop", now + 7), now + 7);
monitor.Apply(new MonitorEvent("c", "postToolUse", now + 8), now + 8);
monitor.Apply(new MonitorEvent("c", "agentStop", now + 7), now + 9);
if (monitor.Current(now + 9).Mood != MonitorMood.InputRequested)
    throw new Exception("A tool completion or older stop cleared an input notification.");
if (monitor.Current(now + 30_008).Mood == MonitorMood.InputRequested)
    throw new Exception("Unresolved input notification did not expire.");
monitor.Apply(new MonitorEvent("c", "userPromptSubmitted", now + 10), now + 10);
if (monitor.Current(now + 10).Mood == MonitorMood.InputRequested)
    throw new Exception("A later user prompt did not resolve the input state.");
if (monitor.Apply(new MonitorEvent("old", "userPromptSubmitted", now), now + 120_001) ||
    monitor.LastAcceptedMs != now + 10)
    throw new Exception("An expired event was accepted as current.");
if (args.Length == 1 && args[0] == "--state-only")
{
    string preferenceDirectory = Path.Combine(Path.GetTempPath(), "companion-character-test-" + Guid.NewGuid().ToString("N"));
    try
    {
        var preference = new CharacterPreference(Path.Combine(preferenceDirectory, "character.txt"));
        if (preference.Load() != CompanionCharacter.Cat) throw new Exception("Missing preference did not default to Cat.");
        preference.Save(CompanionCharacter.Raccoon);
        if (new CharacterPreference(Path.Combine(preferenceDirectory, "character.txt")).Load() != CompanionCharacter.Raccoon)
            throw new Exception("Raccoon selection did not persist.");
        preference.Save(CompanionCharacter.Labrador);
        if (new CharacterPreference(Path.Combine(preferenceDirectory, "character.txt")).Load() != CompanionCharacter.Labrador)
            throw new Exception("Labrador selection did not persist.");
        preference.Save(CompanionCharacter.Bunny);
        if (new CharacterPreference(Path.Combine(preferenceDirectory, "character.txt")).Load() != CompanionCharacter.Bunny)
            throw new Exception("Bunny selection did not persist.");
        preference.Save(CompanionCharacter.Cat);
        if (preference.Load() != CompanionCharacter.Cat) throw new Exception("Cat selection did not persist.");
        File.WriteAllText(Path.Combine(preferenceDirectory, "character.txt"), "invalid");
        try { preference.Load(); throw new Exception("Invalid character was silently accepted."); }
        catch (InvalidDataException) { }
    }
    finally { if (Directory.Exists(preferenceDirectory)) Directory.Delete(preferenceDirectory, true); }
    var isolatedMonitor = new MonitoringState();
    string testPipe = "GitHubCompanionTest-" + Guid.NewGuid().ToString("N");
    using var isolatedListener = new MonitorListener(isolatedMonitor, _ => { }, testPipe);
    Task isolatedTask = isolatedListener.RunAsync();
    async Task SendEvent(MonitorEvent value)
    {
        using var pipe = new NamedPipeClientStream(".", testPipe, PipeDirection.Out, PipeOptions.Asynchronous);
        await pipe.ConnectAsync(2000);
        await JsonSerializer.SerializeAsync(pipe, value);
    }
    long eventTime = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds();
    await SendEvent(new MonitorEvent("session-one", "userPromptSubmitted", eventTime));
    await SendEvent(new MonitorEvent("session-two", "userPromptSubmitted", eventTime));
    for (int i = 0; i < 100 && isolatedMonitor.Snapshot(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds()).Entries.Count < 2; i++)
        await Task.Delay(20);
    if (isolatedMonitor.Snapshot(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds()).Working != 2)
        throw new Exception("New session events did not dynamically reach the isolated listener.");
    isolatedListener.Dispose();
    await isolatedTask;
    using var snapshotServer = new DemoServer(certificate, token, _ => { }, IPAddress.Loopback, 0);
    var manyEntries = Enumerable.Range(1, 256)
        .Select(id => new MonitorEntry(id, id, false, MonitorMood.Working, now, "Folder")).ToArray();
    snapshotServer.SetSnapshot("busy", "Observed agents", new MonitorSummary(new(MonitorMood.Working, "Working"), manyEntries), now);
    Task snapshotTask = snapshotServer.RunAsync();
    using var snapshotDeadline = new CancellationTokenSource(TimeSpan.FromSeconds(60));
    async Task<JsonDocument> ReadSnapshot(bool supportsAgents)
    {
        using var client = new TcpClient();
        await client.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var stream = new SslStream(client.GetStream(), false, (_, _, _, _) => true);
        await stream.AuthenticateAsClientAsync("github-companion.local");
        await stream.WriteAsync(Encoding.UTF8.GetBytes(supportsAgents
            ? "{\"token\":\"test-token\",\"agents\":true}\n" : "{\"token\":\"test-token\"}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(stream, Encoding.UTF8, leaveOpen: true);
        var line = await reader.ReadLineAsync(snapshotDeadline.Token);
        if (line is null || Encoding.UTF8.GetByteCount(line) > (supportsAgents ? 2048 : 512))
            throw new Exception("Snapshot exceeded its negotiated limit.");
        return JsonDocument.Parse(line);
    }
    using var legacy = await ReadSnapshot(false);
    using var expanded = await ReadSnapshot(true);
    if (legacy.RootElement.TryGetProperty("observed", out _) || legacy.RootElement.TryGetProperty("history", out _) ||
        expanded.RootElement.TryGetProperty("history", out _) || expanded.RootElement.TryGetProperty("health", out _) ||
        legacy.RootElement.GetProperty("character").GetString() != "cat" ||
        expanded.RootElement.GetProperty("character").GetString() != "cat" ||
        expanded.RootElement.GetProperty("observed").GetProperty("total").GetInt32() != 256 ||
        expanded.RootElement.GetProperty("observed").GetProperty("agents").GetArrayLength() != 2 ||
        expanded.RootElement.GetProperty("observed").GetProperty("agents")[0].GetProperty("folder").GetString() != "Folder")
        throw new Exception("Snapshot negotiation or roster bounds are incorrect.");
    using (var oldClient = new TcpClient())
    {
        await oldClient.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var oldStream = new SslStream(oldClient.GetStream(), false, (_, _, _, _) => true);
        await oldStream.AuthenticateAsClientAsync("github-companion.local");
        await oldStream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\"}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(oldStream, Encoding.UTF8, leaveOpen: true);
        using var initial = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        snapshotServer.SetCharacter(CompanionCharacter.Raccoon);
        using var updated = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (updated.RootElement.GetProperty("character").GetString() != "raccoon" ||
            updated.RootElement.GetProperty("sequence").GetInt64() <= initial.RootElement.GetProperty("sequence").GetInt64())
            throw new Exception("Character-only update was not sent to a legacy-format client.");
        snapshotServer.SetCharacter(CompanionCharacter.Labrador);
        using var fallback = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (fallback.RootElement.GetProperty("character").GetString() != "cat")
            throw new Exception("A client without Labrador support received an unsupported character.");
        snapshotServer.SetCharacter(CompanionCharacter.Cat);
    }
    using (var dogClient = new TcpClient())
    {
        await dogClient.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var dogStream = new SslStream(dogClient.GetStream(), false, (_, _, _, _) => true);
        await dogStream.AuthenticateAsClientAsync("github-companion.local");
        await dogStream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\",\"agents\":true,\"labrador\":true}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(dogStream, Encoding.UTF8, leaveOpen: true);
        using var first = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        snapshotServer.SetCharacter(CompanionCharacter.Labrador);
        using var updated = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (updated.RootElement.GetProperty("character").GetString() != "labrador" ||
            updated.RootElement.GetProperty("sequence").GetInt64() <= first.RootElement.GetProperty("sequence").GetInt64() ||
            updated.RootElement.GetProperty("mood").GetString() != "busy")
            throw new Exception("Labrador-capable device did not receive the selection.");
        snapshotServer.SetCharacter(CompanionCharacter.Bunny);
        using var fallback = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (fallback.RootElement.GetProperty("character").GetString() != "cat" ||
            fallback.RootElement.GetProperty("sequence").GetInt64() <= updated.RootElement.GetProperty("sequence").GetInt64() ||
            !fallback.RootElement.TryGetProperty("observed", out _))
            throw new Exception("Existing Labrador firmware did not receive a compatible Bunny fallback.");
        snapshotServer.SetCharacter(CompanionCharacter.Cat);
    }
    using (var bunnyClient = new TcpClient())
    {
        await bunnyClient.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var stream = new SslStream(bunnyClient.GetStream(), false, (_, _, _, _) => true);
        await stream.AuthenticateAsClientAsync("github-companion.local");
        await stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\",\"agents\":true,\"labrador\":true,\"bunny\":true}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(stream, Encoding.UTF8, leaveOpen: true);
        using var initial = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        snapshotServer.SetCharacter(CompanionCharacter.Bunny);
        using var updated = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (updated.RootElement.GetProperty("character").GetString() != "bunny" ||
            updated.RootElement.GetProperty("sequence").GetInt64() <= initial.RootElement.GetProperty("sequence").GetInt64() ||
            updated.RootElement.GetProperty("mood").GetString() != "busy" ||
            !updated.RootElement.TryGetProperty("observed", out _))
            throw new Exception("Bunny-capable device did not receive the selection and current state.");
        snapshotServer.SetSnapshot("input", "Input requested", null, now);
        using var status = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (status.RootElement.GetProperty("character").GetString() != "bunny" ||
            status.RootElement.GetProperty("mood").GetString() != "input")
            throw new Exception("A status update lost the selected Bunny.");
        snapshotServer.SetCharacter(CompanionCharacter.Cat);
        snapshotServer.SetSnapshot("busy", "Observed agents",
            new MonitorSummary(new(MonitorMood.Working, "Working"), manyEntries), now);
    }
    using (var raccoonFirmware = new TcpClient())
    {
        await raccoonFirmware.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var stream = new SslStream(raccoonFirmware.GetStream(), false, (_, _, _, _) => true);
        await stream.AuthenticateAsClientAsync("github-companion.local");
        await stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\",\"agents\":true}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(stream, Encoding.UTF8, leaveOpen: true);
        using var initial = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        snapshotServer.SetCharacter(CompanionCharacter.Labrador);
        using var fallback = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (fallback.RootElement.GetProperty("character").GetString() != "cat" ||
            fallback.RootElement.GetProperty("sequence").GetInt64() <= initial.RootElement.GetProperty("sequence").GetInt64() ||
            !fallback.RootElement.TryGetProperty("observed", out _))
            throw new Exception("Raccoon firmware did not receive a compatible character and roster update.");
        snapshotServer.SetCharacter(CompanionCharacter.Cat);
    }
    var historyEvents = Enumerable.Range(1, 5)
        .Select(i => new MonitorHistoryEntry(i, i, 1, i % 2 == 0, "b", "Folder", now - i * 1000))
        .Reverse().ToArray();
    snapshotServer.SetHistory(historyEvents, now);
    using (var historyClient = new TcpClient())
    {
        await historyClient.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var stream = new SslStream(historyClient.GetStream(), false, (_, _, _, _) => true);
        await stream.AuthenticateAsClientAsync("github-companion.local");
        await stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\",\"agents\":true,\"history\":true,\"health\":true}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(stream, Encoding.UTF8, leaveOpen: true);
        using var first = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        var firstHistory = first.RootElement.GetProperty("history");
        var firstHealth = first.RootElement.GetProperty("health");
        if (firstHealth.GetProperty("events").GetString() != "none" ||
            firstHealth.GetProperty("coverage").GetString() != "unknown" ||
            !firstHealth.GetProperty("live").GetBoolean())
            throw new Exception("Negotiated health did not preserve unknown monitoring coverage.");
        if (firstHistory.GetProperty("total").GetInt32() != 5 ||
            firstHistory.GetProperty("offset").GetInt32() != 0 ||
            firstHistory.GetProperty("events").GetArrayLength() != 2 ||
            firstHistory.GetProperty("events")[0].GetProperty("id").GetInt32() != 5 ||
            firstHistory.GetProperty("events")[0].GetProperty("folder").GetString() != "Folder")
            throw new Exception("History negotiation or first page is incorrect.");
        await stream.WriteAsync(Encoding.UTF8.GetBytes("{\"history\":4}\n"), snapshotDeadline.Token);
        using var last = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        var lastHistory = last.RootElement.GetProperty("history");
        if (lastHistory.GetProperty("offset").GetInt32() != 4 ||
            lastHistory.GetProperty("events").GetArrayLength() != 1 ||
            lastHistory.GetProperty("events")[0].GetProperty("id").GetInt32() != 1 ||
            last.RootElement.GetProperty("sequence").GetInt64() <= first.RootElement.GetProperty("sequence").GetInt64())
            throw new Exception("History pagination did not preserve the requested page.");
        snapshotServer.SetSnapshot("idle");
        using var demo = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (demo.RootElement.GetProperty("mood").GetString() != "idle" ||
            demo.RootElement.GetProperty("history").GetProperty("total").GetInt32() != 5 ||
            demo.RootElement.GetProperty("observed").ValueKind != JsonValueKind.Null)
            throw new Exception("Demo mode discarded or fabricated observed activity.");
        snapshotServer.SetHealth(MonitoringHealth.From(now - 120_000, now, false));
        using var healthUpdate = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        var updatedHealth = healthUpdate.RootElement.GetProperty("health");
        if (updatedHealth.GetProperty("events").GetString() != "stale" ||
            updatedHealth.GetProperty("age").GetInt32() != 120 ||
            updatedHealth.GetProperty("live").GetBoolean() ||
            updatedHealth.GetProperty("coverage").GetString() != "unknown")
            throw new Exception("Health changes did not reach the device independently of demo mood.");
    }
    snapshotServer.SetSnapshot("busy", "Observed agents",
        new MonitorSummary(new(MonitorMood.Working, "Working"), manyEntries), now);
    using (var pagedClient = new TcpClient())
    {
        await pagedClient.ConnectAsync(IPAddress.Loopback, snapshotServer.Port, snapshotDeadline.Token);
        using var pagedStream = new SslStream(pagedClient.GetStream(), false, (_, _, _, _) => true);
        await pagedStream.AuthenticateAsClientAsync("github-companion.local");
        await pagedStream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\",\"agents\":true}\n"), snapshotDeadline.Token);
        using var reader = new StreamReader(pagedStream, Encoding.UTF8, leaveOpen: true);
        await reader.ReadLineAsync(snapshotDeadline.Token);
        snapshotServer.SetCharacter(CompanionCharacter.Raccoon);
        using (var characterUpdate = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!))
            if (characterUpdate.RootElement.GetProperty("character").GetString() != "raccoon" ||
                characterUpdate.RootElement.GetProperty("mood").GetString() != "busy")
                throw new Exception("Character update did not preserve the current state.");
        snapshotServer.SetSnapshot("busy", "Observed agents",
            new MonitorSummary(new(MonitorMood.Working, "Working"), manyEntries), now);
        using (var retained = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!))
            if (retained.RootElement.GetProperty("character").GetString() != "raccoon")
                throw new Exception("A state update lost the selected character.");
        await pagedStream.WriteAsync(Encoding.UTF8.GetBytes("{\"offset\":254}\n"), snapshotDeadline.Token);
        using var last = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        var page = last.RootElement.GetProperty("observed");
        if (page.GetProperty("offset").GetInt32() != 254 ||
            page.GetProperty("agents")[1].GetProperty("id").GetInt32() != 256)
            throw new Exception("The last observed agents could not be paged.");
        snapshotServer.SetSnapshot("busy", "Observed agents",
            new MonitorSummary(new(MonitorMood.Working, "Working"), manyEntries.Take(3).ToArray()), now);
        using var shrunk = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        var updated = shrunk.RootElement.GetProperty("observed");
        if (updated.GetProperty("offset").GetInt32() != 2 ||
            updated.GetProperty("agents")[0].GetProperty("id").GetInt32() != 3)
            throw new Exception("A removed page was not clamped to the last available agent.");
        await pagedStream.WriteAsync(Encoding.UTF8.GetBytes("{\"offset\":0}\n"), snapshotDeadline.Token);
        using var first = JsonDocument.Parse((await reader.ReadLineAsync(snapshotDeadline.Token))!);
        if (first.RootElement.GetProperty("observed").GetProperty("agents")[0].GetProperty("id").GetInt32() != 1)
            throw new Exception("Previous page did not return to the first agent.");
    }
    snapshotServer.Dispose();
    await snapshotTask;
    Console.WriteLine("Monitoring state checks passed.");
    return;
}
if (args.Length != 1) throw new Exception("Pass the built hook executable path.");
var liveMonitor = new MonitoringState();
string integrationPipe = "GitHubCompanionTest-" + Guid.NewGuid().ToString("N");
using var bridge = new MonitorListener(liveMonitor, Console.WriteLine, integrationPipe);
Task bridgeTask = bridge.RunAsync();
async Task<(int ExitCode, string Output, string Errors)> RunHook(string kind, object payload)
{
    using var hook = new Process();
    hook.StartInfo = new ProcessStartInfo(args[0])
    {
        UseShellExecute = false, RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true,
    };
    hook.StartInfo.ArgumentList.Add(kind);
    hook.StartInfo.ArgumentList.Add(integrationPipe);
    hook.Start();
    await hook.StandardInput.WriteAsync(JsonSerializer.Serialize(payload));
    hook.StandardInput.Close();
    string output = await hook.StandardOutput.ReadToEndAsync();
    string errors = await hook.StandardError.ReadToEndAsync();
    await hook.WaitForExitAsync();
    return (hook.ExitCode, output, errors);
}
var concurrent = await Task.WhenAll(Enumerable.Range(0, 16).Select(i =>
    RunHook("userPromptSubmitted", new
    {
        sessionId = $"parallel-{i}",
        timestamp = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds(),
        prompt = "private prompt",
    })));
if (concurrent.Any(result => result.ExitCode != 0 || result.Output.Trim() != "{}" || result.Errors.Length != 0))
    throw new Exception("Concurrent hooks did not deliver safely: " +
        string.Join("; ", concurrent.Where(result => result.ExitCode != 0 ||
            result.Output.Trim() != "{}" || result.Errors.Length != 0)
            .Select(result => $"exit={result.ExitCode}, stdout={result.Output.Trim()}, stderr={result.Errors.Trim()}")));
for (int i = 0; i < 100 && liveMonitor.History().Count < 16; i++)
    await Task.Delay(20);
if (liveMonitor.History().Count < 16)
    throw new Exception("Concurrent hook events did not reach history.");
var delivered = await RunHook("notification", new
{
    sessionId = "test-session",
    timestamp = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds(),
    notification_type = "elicitation_dialog",
    message = "private question text must not be forwarded",
    cwd = @"C:\private\CompanionProject",
});
if (delivered.ExitCode != 0 || delivered.Output.Trim() != "{}" || delivered.Errors.Length != 0)
    throw new Exception("Hook did not deliver safely.");
for (int i = 0; i < 50 && liveMonitor.Current(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds()).Mood != MonitorMood.InputRequested; i++)
    await Task.Delay(20);
if (liveMonitor.Current(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds()).Message != "Input requested")
    throw new Exception("Notification did not reach the monitor.");
if (!liveMonitor.Snapshot(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds()).Entries.Any(entry => entry.Workspace == "CompanionProject"))
    throw new Exception("The sanitized folder label did not reach the monitor.");
if (!liveMonitor.History().Any(entry => entry.Code == "i" && entry.Workspace == "CompanionProject"))
    throw new Exception("The hook notification did not reach observed history.");
using (var endToEnd = new DemoServer(certificate, token, _ => { }, IPAddress.Loopback, 0))
{
    endToEnd.SetHistory(liveMonitor.History(), DateTimeOffset.UtcNow.ToUnixTimeMilliseconds());
    Task historyServerTask = endToEnd.RunAsync();
    using var historyDeadline = new CancellationTokenSource(TimeSpan.FromSeconds(15));
    using var client = new TcpClient();
    await client.ConnectAsync(IPAddress.Loopback, endToEnd.Port, historyDeadline.Token);
    using var stream = new SslStream(client.GetStream(), false, (_, _, _, _) => true);
    await stream.AuthenticateAsClientAsync("github-companion.local");
    await stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\",\"agents\":true,\"history\":true}\n"), historyDeadline.Token);
    using var reader = new StreamReader(stream, Encoding.UTF8, leaveOpen: true);
    string wire = (await reader.ReadLineAsync(historyDeadline.Token))!;
    using var snapshot = JsonDocument.Parse(wire);
    var entry = snapshot.RootElement.GetProperty("history").GetProperty("events")[0];
    if (entry.GetProperty("code").GetString() != "i" || entry.GetProperty("folder").GetString() != "CompanionProject" ||
        wire.Contains("private", StringComparison.OrdinalIgnoreCase) || wire.Contains("elicitation", StringComparison.OrdinalIgnoreCase))
        throw new Exception("Hook-to-device history lost its sanitized event or leaked private payload content.");
    endToEnd.Dispose();
    await historyServerTask;
}
bridge.Dispose();
await bridgeTask;
var unavailable = await RunHook("userPromptSubmitted", new
{
    sessionId = "unavailable",
    timestamp = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds(),
    prompt = "private prompt",
});
if (unavailable.ExitCode != 0 || unavailable.Output.Trim() != "{}" ||
    !unavailable.Errors.Contains("could not be delivered") || unavailable.Errors.Contains("private prompt"))
    throw new Exception("Unavailable monitor did not fail open without exposing input.");
using var server = new DemoServer(certificate, token, Console.WriteLine, IPAddress.Loopback, 0);
server.Initialize();
Task serverTask = server.RunAsync();
using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(15));
if (!server.IsListening || server.ConnectedClients != 0)
    throw new Exception("Server connection indicator did not start as listening with no clients.");

async Task<(TcpClient client, SslStream stream)> ConnectAsync()
{
    var client = new TcpClient();
    await client.ConnectAsync(IPAddress.Loopback, server.Port, deadline.Token);
    var stream = new SslStream(client.GetStream(), false, (_, remote, _, errors) =>
        (errors & SslPolicyErrors.RemoteCertificateNameMismatch) == 0 &&
        remote is not null && certificate.RawData.AsSpan().SequenceEqual(remote.GetRawCertData()));
    await stream.AuthenticateAsClientAsync("github-companion.local");
    return (client, stream);
}

var denied = await ConnectAsync();
using (denied.client)
using (denied.stream)
{
    await denied.stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"wrong\"}\n"), deadline.Token);
    var buffer = new byte[1];
    if (await denied.stream.ReadAsync(buffer, deadline.Token) != 0)
        throw new Exception("Unauthenticated client received a snapshot.");
}
if (server.ConnectedClients != 0) throw new Exception("An unauthenticated client was counted as connected.");

var malformed = await ConnectAsync();
using (malformed.client)
using (malformed.stream)
{
    await malformed.stream.WriteAsync(Encoding.UTF8.GetBytes("[]\n"), deadline.Token);
    var buffer = new byte[1];
    if (await malformed.stream.ReadAsync(buffer, deadline.Token) != 0)
        throw new Exception("Malformed handshake received a snapshot.");
}

using (var badClient = new TcpClient())
{
    await badClient.ConnectAsync(IPAddress.Loopback, server.Port, deadline.Token);
    using var badStream = new SslStream(badClient.GetStream(), false, (_, _, _, _) => false);
    bool rejected = false;
    try { await badStream.AuthenticateAsClientAsync("github-companion.local"); }
    catch (AuthenticationException) { rejected = true; }
    if (!rejected) throw new Exception("Untrusted certificate was accepted.");
}

var accepted = await ConnectAsync();
using (accepted.client)
using (accepted.stream)
using (var reader = new StreamReader(accepted.stream, Encoding.UTF8, leaveOpen: true))
{
    await accepted.stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\"}\n"), deadline.Token);
    using var initial = JsonDocument.Parse((await reader.ReadLineAsync(deadline.Token))!);
    if (initial.RootElement.GetProperty("mood").GetString() != "idle")
        throw new Exception("Initial demo snapshot is incorrect.");
    if (server.ConnectedClients != 1) throw new Exception("Authenticated connection was not counted.");
    var second = await ConnectAsync();
    using (second.client)
    using (second.stream)
    using (var secondReader = new StreamReader(second.stream, Encoding.UTF8, leaveOpen: true))
    {
        await second.stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\"}\n"), deadline.Token);
        await secondReader.ReadLineAsync(deadline.Token);
        if (server.ConnectedClients != 2) throw new Exception("Multiple connections were not counted.");
    }
    for (int i = 0; i < 140 && server.ConnectedClients != 1; i++) await Task.Delay(50, deadline.Token);
    if (server.ConnectedClients != 1) throw new Exception("Disconnected client remained in the connection count.");
    long sequence = initial.RootElement.GetProperty("sequence").GetInt64();
    server.SetSnapshot("busy");
    while (true)
    {
        using var updated = JsonDocument.Parse((await reader.ReadLineAsync(deadline.Token))!);
        if (updated.RootElement.GetProperty("mood").GetString() != "busy") continue;
        if (updated.RootElement.GetProperty("sequence").GetInt64() <= sequence)
            throw new Exception("Updated snapshot is incorrect.");
        break;
    }
}
var reconnected = await ConnectAsync();
using (reconnected.client)
using (reconnected.stream)
using (var reader = new StreamReader(reconnected.stream, Encoding.UTF8, leaveOpen: true))
{
    await reconnected.stream.WriteAsync(Encoding.UTF8.GetBytes("{\"token\":\"test-token\"}\n"), deadline.Token);
    using var restored = JsonDocument.Parse((await reader.ReadLineAsync(deadline.Token))!);
    if (restored.RootElement.GetProperty("mood").GetString() != "busy")
        throw new Exception("Reconnect did not receive the current snapshot.");
}
server.Dispose();
await serverTask;
if (server.IsListening) throw new Exception("Stopped server was still shown as listening.");
Console.WriteLine("Protocol checks passed.");
}
finally
{
    using var privateKey = certificate.GetRSAPrivateKey() as RSACng;
    privateKey?.Key.Delete();
}
