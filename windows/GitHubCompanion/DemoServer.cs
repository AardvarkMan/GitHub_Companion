using System.Net;
using System.Net.Security;
using System.Net.Sockets;
using System.Security.Authentication;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using System.Text.Json;

namespace GitHubCompanion;

internal sealed class DemoServer(X509Certificate2 certificate, string token, Action<string> status,
    IPAddress? bindAddress = null, int port = 37841) : IDisposable
{
    private readonly CancellationTokenSource stop = new();
    private readonly TcpListener listener = new(bindAddress ?? IPAddress.Any, port);
    private readonly SemaphoreSlim clients = new(4);
    private int listening;
    private int connectedClients;
    private readonly string epoch = Convert.ToHexString(RandomNumberGenerator.GetBytes(16));
    private sealed record Snapshot(string Mood, string Message, MonitorSummary? Summary, long NowMs,
        CompanionCharacter Character, IReadOnlyList<MonitorHistoryEntry> History, long HistoryNowMs, MonitoringHealth Health);
    private Snapshot snapshot = new("unknown", "Monitoring status unknown", null, 0, CompanionCharacter.Cat,
        Array.Empty<MonitorHistoryEntry>(), 0, new MonitoringHealth("none", -1, true));

    public int Port => ((IPEndPoint)listener.LocalEndpoint).Port;
    public bool IsListening => Volatile.Read(ref listening) != 0;
    public int ConnectedClients => Volatile.Read(ref connectedClients);
    public void Initialize() => SetSnapshot("idle");

    public void SetSnapshot(string mood, string? explicitMessage = null, MonitorSummary? summary = null, long nowMs = 0)
    {
        var message = mood switch
        {
            "busy" => "Demo: working",
            "input" => "Demo: input requested",
            "happy" => "Demo: turn finished",
            "error" => "Demo: error",
            _ => "Demo: idle",
        };
        message = explicitMessage ?? message;
        Snapshot current, updated;
        do
        {
            current = Volatile.Read(ref snapshot);
            updated = current with { Mood = mood, Message = message, Summary = summary, NowMs = nowMs };
        } while (!ReferenceEquals(Interlocked.CompareExchange(ref snapshot, updated, current), current));
    }

    public void SetCharacter(CompanionCharacter character)
    {
        _ = CharacterPreference.WireName(character);
        Snapshot current, updated;
        do
        {
            current = Volatile.Read(ref snapshot);
            if (current.Character == character) return;
            updated = current with { Character = character };
        } while (!ReferenceEquals(Interlocked.CompareExchange(ref snapshot, updated, current), current));
    }

    public void SetHistory(IReadOnlyList<MonitorHistoryEntry> history, long nowMs)
    {
        Snapshot current, updated;
        do
        {
            current = Volatile.Read(ref snapshot);
            updated = current with { History = history, HistoryNowMs = nowMs };
        } while (!ReferenceEquals(Interlocked.CompareExchange(ref snapshot, updated, current), current));
    }

    public void SetHealth(MonitoringHealth health)
    {
        Snapshot current, updated;
        do
        {
            current = Volatile.Read(ref snapshot);
            if (current.Health == health) return;
            updated = current with { Health = health };
        } while (!ReferenceEquals(Interlocked.CompareExchange(ref snapshot, updated, current), current));
    }

    private string SerializeSnapshot(Snapshot current, long sequence, bool supportsAgents, bool supportsLabrador,
        bool supportsBunny, bool supportsHistory, bool supportsHealth, int requestedOffset, int requestedHistoryOffset)
    {
        var summary = current.Summary;
        int total = summary?.Entries.Count ?? 0;
        int offset = total == 0 ? 0 : Math.Min(requestedOffset, ((total - 1) / 2) * 2);
        var agents = summary?.Entries.Skip(offset).Take(2).Select(entry => new
        {
            id = entry.Id,
            root = entry.Session,
            child = entry.IsSubagent,
            folder = entry.Workspace,
            state = entry.Mood switch
            {
                MonitorMood.Working => "w", MonitorMood.InputRequested => "i",
                MonitorMood.TurnFinished => "t", MonitorMood.Idle => "d",
                MonitorMood.Error => "e", _ => "u",
            },
            age = Math.Clamp((current.NowMs - entry.ReceivedMs) / 1000, 0, 120),
        }).ToArray();
        bool unsupported = (current.Character == CompanionCharacter.Labrador && !supportsLabrador) ||
                           (current.Character == CompanionCharacter.Bunny && !supportsBunny);
        string character = CharacterPreference.WireName(unsupported ? CompanionCharacter.Cat : current.Character);
        var observed = summary is null ? null : new { working = summary.Working, input = summary.Input, total, offset, partial = summary.CapacityExceeded, agents };
        int historyTotal = current.History.Count;
        int historyOffset = historyTotal == 0 ? 0 : Math.Min(requestedHistoryOffset, ((historyTotal - 1) / 2) * 2);
        var history = current.History.Skip(historyOffset).Take(2).Select(entry => new
        {
            id = entry.Id, root = entry.Session, child = entry.IsSubagent,
            code = entry.Code, folder = entry.Workspace,
            age = Math.Clamp((current.HistoryNowMs - entry.ReceivedMs) / 1000, 0, 8_640_000),
        }).ToArray();
        var health = new { events = current.Health.Events, age = current.Health.Age,
            live = current.Health.Live, coverage = "unknown" };
        return (supportsHistory && supportsHealth ? JsonSerializer.Serialize(new
        {
            version = 1, epoch, sequence, mood = current.Mood, message = current.Message, character,
            observed, history = new { total = historyTotal, offset = historyOffset, events = history }, health,
        }) : supportsHealth ? JsonSerializer.Serialize(new
        {
            version = 1, epoch, sequence, mood = current.Mood, message = current.Message, character,
            observed, health,
        }) : supportsHistory ? JsonSerializer.Serialize(new
        {
            version = 1, epoch, sequence, mood = current.Mood, message = current.Message, character,
            observed, history = new { total = historyTotal, offset = historyOffset, events = history },
        }) : supportsAgents ? JsonSerializer.Serialize(new
        {
            version = 1, epoch, sequence, mood = current.Mood, message = current.Message, character,
            observed,
        }) : JsonSerializer.Serialize(new
        {
            version = 1, epoch, sequence, mood = current.Mood, message = current.Message, character,
        })) + "\n";
    }

    public async Task RunAsync()
    {
        try
        {
            listener.Start();
            Volatile.Write(ref listening, 1);
            status($"Companion server listening on port {Port}.");
            while (!stop.IsCancellationRequested)
            {
                var client = await listener.AcceptTcpClientAsync(stop.Token);
                if (!clients.Wait(0)) { client.Dispose(); continue; }
                _ = HandleAsync(client);
            }
        }
        catch (OperationCanceledException) when (stop.IsCancellationRequested) { }
        catch (Exception ex) { status("Companion server stopped: " + ex.Message); }
        finally { Volatile.Write(ref listening, 0); }
    }

    private async Task HandleAsync(TcpClient client)
    {
        bool authenticated = false;
        try
        {
            using (client)
            using (var stream = new SslStream(client.GetStream()))
            using (var deadline = CancellationTokenSource.CreateLinkedTokenSource(stop.Token))
            {
                deadline.CancelAfter(TimeSpan.FromSeconds(10));
                await stream.AuthenticateAsServerAsync(new SslServerAuthenticationOptions
                {
                    ServerCertificate = certificate,
                    EnabledSslProtocols = SslProtocols.Tls12 | SslProtocols.Tls13,
                }, deadline.Token);
                var line = await ReadLineAsync(stream, 512, deadline.Token);
                using var hello = JsonDocument.Parse(line);
                if (hello.RootElement.ValueKind != JsonValueKind.Object ||
                    !hello.RootElement.TryGetProperty("token", out var value) ||
                    value.ValueKind != JsonValueKind.String ||
                    !CryptographicOperations.FixedTimeEquals(
                        Encoding.UTF8.GetBytes(value.GetString() ?? ""),
                        Encoding.UTF8.GetBytes(token)))
                {
                    status("A device failed authentication.");
                    return;
                }
                Interlocked.Increment(ref connectedClients);
                authenticated = true;
                status("A companion device connected.");
                bool supportsAgents = hello.RootElement.TryGetProperty("agents", out var agentSupport) &&
                    agentSupport.ValueKind == JsonValueKind.True;
                bool supportsLabrador = hello.RootElement.TryGetProperty("labrador", out var labradorSupport) &&
                    labradorSupport.ValueKind == JsonValueKind.True;
                bool supportsBunny = hello.RootElement.TryGetProperty("bunny", out var bunnySupport) &&
                    bunnySupport.ValueKind == JsonValueKind.True;
                bool supportsHistory = supportsAgents && hello.RootElement.TryGetProperty("history", out var historySupport) &&
                    historySupport.ValueKind == JsonValueKind.True;
                bool supportsHealth = supportsAgents && hello.RootElement.TryGetProperty("health", out var healthSupport) &&
                    healthSupport.ValueKind == JsonValueKind.True;
                int offset = 0;
                int historyOffset = 0;
                long sequence = 0;
                Snapshot? previous = null;
                int previousOffset = -1;
                int previousHistoryOffset = -1;
                byte[] data = Array.Empty<byte>();
                Task<string>? pendingRequest = supportsAgents ? ReadLineAsync(stream, 128, stop.Token) : null;
                while (!stop.IsCancellationRequested)
                {
                    var current = Volatile.Read(ref snapshot);
                    if (supportsAgents)
                    {
                        int total = current.Summary?.Entries.Count ?? 0;
                        offset = total == 0 ? 0 : Math.Min(offset, ((total - 1) / 2) * 2);
                    }
                    if (supportsHistory)
                        historyOffset = current.History.Count == 0 ? 0 :
                            Math.Min(historyOffset, ((current.History.Count - 1) / 2) * 2);
                    bool changed = previous is null || (supportsAgents
                        ? !ReferenceEquals(previous, current) || offset != previousOffset ||
                          (supportsHistory && historyOffset != previousHistoryOffset)
                        : previous.Mood != current.Mood || previous.Message != current.Message || previous.Character != current.Character);
                    if (changed)
                    {
                        data = Encoding.UTF8.GetBytes(SerializeSnapshot(current, ++sequence, supportsAgents,
                            supportsLabrador, supportsBunny, supportsHistory, supportsHealth, offset, historyOffset));
                        previous = current;
                        previousOffset = offset;
                        previousHistoryOffset = historyOffset;
                    }
                    using var writeDeadline = CancellationTokenSource.CreateLinkedTokenSource(stop.Token);
                    writeDeadline.CancelAfter(TimeSpan.FromSeconds(5));
                    await stream.WriteAsync(data, writeDeadline.Token);
                    var wait = Task.Delay(TimeSpan.FromSeconds(2), stop.Token);
                    if (pendingRequest is not null && await Task.WhenAny(wait, pendingRequest) == pendingRequest)
                    {
                        using var request = JsonDocument.Parse(await pendingRequest);
                        if (request.RootElement.ValueKind != JsonValueKind.Object)
                            throw new IOException("Invalid page request.");
                        bool historyRequest = supportsHistory && request.RootElement.TryGetProperty("history", out _);
                        if (!request.RootElement.TryGetProperty(historyRequest ? "history" : "offset", out var valueOffset) ||
                            valueOffset.ValueKind != JsonValueKind.Number ||
                            !valueOffset.TryGetInt32(out int requested) ||
                            requested < 0 || requested > (historyRequest ? 30 : 254) || requested % 2 != 0)
                            throw new IOException("Invalid page request.");
                        if (historyRequest) historyOffset = requested;
                        else offset = requested;
                        pendingRequest = ReadLineAsync(stream, 128, stop.Token);
                    }
                    else await wait;
                }
            }
        }
        catch (OperationCanceledException) when (stop.IsCancellationRequested) { }
        catch (Exception ex) when (ex is IOException or AuthenticationException or JsonException or OperationCanceledException or SocketException)
        {
            status("Device connection ended: " + ex.Message);
        }
        finally
        {
            if (authenticated) Interlocked.Decrement(ref connectedClients);
            clients.Release();
        }
    }

    private static async Task<string> ReadLineAsync(Stream stream, int limit, CancellationToken token)
    {
        var bytes = new List<byte>();
        var one = new byte[1];
        while (bytes.Count < limit)
        {
            if (await stream.ReadAsync(one, token) == 0) throw new IOException("Unexpected end of stream.");
            if (one[0] == '\n') return Encoding.UTF8.GetString(bytes.ToArray());
            bytes.Add(one[0]);
        }
        throw new IOException("Handshake too large.");
    }

    public void Dispose()
    {
        stop.Cancel();
        listener.Stop();
    }
}
