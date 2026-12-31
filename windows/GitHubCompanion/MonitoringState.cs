namespace GitHubCompanion;

internal enum MonitorMood { Unknown, Idle, Working, InputRequested, TurnFinished, Error, Ended }

internal sealed record MonitorEvent(
    string SessionId, string Kind, long TimestampMs, string? Reason = null, bool IsSubagent = false,
    string? AgentId = null, string? Workspace = null);

internal sealed record MonitorView(MonitorMood Mood, string Message);
internal sealed record MonitoringHealth(string Events, int Age, bool Live)
{
    public static MonitoringHealth From(long? lastAcceptedMs, long nowMs, bool live)
    {
        if (!lastAcceptedMs.HasValue) return new("none", -1, live);
        if (lastAcceptedMs.Value > nowMs) return new("clock", -1, live);
        long elapsed = nowMs - lastAcceptedMs.Value;
        int age = (int)Math.Min(elapsed / 5000 * 5, 8_640_000);
        return new(elapsed < 120_000 ? "recent" : "stale", age, live);
    }

    public string Description => Events switch
    {
        "none" => "no events since app start",
        "recent" => $"event {Age}s ago",
        "stale" => $"last event {Age}s ago (stale)",
        _ => "event age unknown",
    };
}
internal sealed record MonitorEntry(int Id, int Session, bool IsSubagent, MonitorMood Mood, long ReceivedMs,
    string? Workspace = null);
internal sealed record MonitorHistoryEntry(long Sequence, int Id, int Session, bool IsSubagent, string Code,
    string? Workspace, long ReceivedMs)
{
    public string Label => Code switch
    {
        "s" => "Session started",
        "p" => "Prompt submitted",
        "b" => "Tool started",
        "f" => "Tool finished",
        "i" => "Input requested",
        "t" => IsSubagent ? "Subagent stopped" : "Turn finished",
        "e" => "Error or timeout",
        "x" => "Session ended",
        _ => throw new InvalidOperationException("Unknown history event."),
    };
}
internal sealed record MonitorSummary(MonitorView View, IReadOnlyList<MonitorEntry> Entries, bool CapacityExceeded = false)
{
    public int Working => Entries.Count(entry => entry.Mood == MonitorMood.Working);
    public int Input => Entries.Count(entry => entry.Mood == MonitorMood.InputRequested);
}

internal sealed class MonitoringState
{
    private sealed record Session(MonitorMood Mood, long EventTimestampMs, long ReceivedMs, int Id, int Root, bool Terminal,
        string? Workspace, long WorkspaceTimestampMs);
    private readonly Dictionary<(string SessionId, string? AgentId), Session> sessions = new();
    private readonly Queue<MonitorHistoryEntry> history = new();
    private readonly object gate = new();
    private long historySequence;
    private int nextId = 1;
    private int nextRoot = 1;
    private long? lastAcceptedMs;
    private bool capacityExceeded;
    private const long StaleMs = 120_000;
    private const long CelebrationMs = 10_000;
    internal const int HistoryLimit = 32;

    public long? LastAcceptedMs
    {
        get { lock (gate) return lastAcceptedMs; }
    }

    public bool Apply(MonitorEvent value, long nowMs)
    {
        if (string.IsNullOrWhiteSpace(value.SessionId) || value.SessionId.Length > 128 ||
            value.IsSubagent != !string.IsNullOrWhiteSpace(value.AgentId) || value.AgentId?.Length > 128 ||
            (value.Workspace is not null && (value.Workspace.Length is < 1 or > 16 ||
                value.Workspace.Any(c => c < 32 || c > 126 || c is '/' or '\\' or ':'))) ||
            value.TimestampMs < 0 || value.TimestampMs > nowMs + 60_000 ||
            value.TimestampMs < nowMs - StaleMs)
            return false;
        MonitorMood? mood = value.Kind switch
        {
            "sessionStart" => MonitorMood.Unknown,
            "userPromptSubmitted" or "preToolUse" or "postToolUse" => MonitorMood.Working,
            "inputRequested" when value.Reason is "permission_prompt" or "elicitation_dialog" => MonitorMood.InputRequested,
            "agentStop" => value.IsSubagent ? MonitorMood.Ended : MonitorMood.TurnFinished,
            "errorOccurred" => MonitorMood.Error,
            "sessionEnd" when value.Reason is "error" or "timeout" => MonitorMood.Error,
            "sessionEnd" when value.Reason is "complete" or "abort" or "user_exit" => MonitorMood.Ended,
            _ => null,
        };
        if (mood is null) return false;

        lock (gate)
        {
            var key = (value.SessionId, value.AgentId);
            if (sessions.TryGetValue(key, out var previous) &&
                value.TimestampMs < previous.EventTimestampMs)
                return true;
            if (previous is not null && previous.Mood == MonitorMood.InputRequested &&
                value.TimestampMs == previous.EventTimestampMs && value.Kind != "inputRequested")
                return true;
            if (previous is not null && previous.Mood == MonitorMood.InputRequested &&
                nowMs - previous.ReceivedMs < 30_000 &&
                value.Kind is "preToolUse" or "postToolUse")
            {
                sessions[key] = previous with { EventTimestampMs = value.TimestampMs };
                UpdateWorkspace(value);
                lastAcceptedMs = nowMs;
                RecordHistory(value, sessions[key], nowMs);
                return true;
            }
            if (!sessions.ContainsKey(key) && sessions.Count >= 256)
            {
                foreach (var id in sessions.Where(pair => nowMs - pair.Value.ReceivedMs >= StaleMs)
                             .Select(pair => pair.Key).ToArray())
                    sessions.Remove(id);
                if (sessions.Count >= 256)
                {
                    capacityExceeded = true;
                    return false;
                }
            }
            int root = previous?.Root ?? sessions.Where(pair => pair.Key.SessionId == value.SessionId)
                .Select(pair => pair.Value.Root).FirstOrDefault();
            if (root == 0) root = nextRoot++;
            var inherited = sessions.Where(pair => pair.Key.SessionId == value.SessionId && pair.Value.Workspace is not null)
                .OrderByDescending(pair => pair.Value.WorkspaceTimestampMs).Select(pair => pair.Value).FirstOrDefault();
            sessions[key] = new Session(mood.Value, value.TimestampMs, nowMs, previous?.Id ?? nextId++, root,
                value.Kind == "sessionEnd" || (value.IsSubagent && value.Kind == "agentStop"),
                inherited?.Workspace, inherited?.WorkspaceTimestampMs ?? -1);
            UpdateWorkspace(value);
            lastAcceptedMs = nowMs;
            RecordHistory(value, sessions[key], nowMs);
            if (!value.IsSubagent && value.Kind == "sessionEnd")
                foreach (var child in sessions.Where(pair => pair.Key.SessionId == value.SessionId &&
                             pair.Key.AgentId is not null && pair.Value.EventTimestampMs <= value.TimestampMs)
                             .Select(pair => pair.Key).ToArray())
                    sessions.Remove(child);
            return true;
        }
    }

    public MonitorView Current(long nowMs) => Snapshot(nowMs).View;

    public IReadOnlyList<MonitorHistoryEntry> History()
    {
        lock (gate) return history.Reverse().ToArray();
    }

    private void RecordHistory(MonitorEvent value, Session session, long nowMs)
    {
        string code = value.Kind switch
        {
            "sessionStart" => "s",
            "userPromptSubmitted" => "p",
            "preToolUse" => "b",
            "postToolUse" => "f",
            "inputRequested" => "i",
            "agentStop" => "t",
            "errorOccurred" => "e",
            "sessionEnd" when value.Reason is "error" or "timeout" => "e",
            "sessionEnd" => "x",
            _ => throw new InvalidOperationException("Unsupported history event."),
        };
        if (history.Count == HistoryLimit) history.Dequeue();
        history.Enqueue(new MonitorHistoryEntry(++historySequence, session.Id, session.Root, value.IsSubagent,
            code, session.Workspace, nowMs));
    }

    public MonitorSummary Snapshot(long nowMs)
    {
        lock (gate)
        {
            var fresh = sessions.Where(pair => nowMs >= pair.Value.ReceivedMs && nowMs - pair.Value.ReceivedMs < StaleMs)
                .Select(pair => (pair.Key, State: pair.Value.Mood switch
                {
                    MonitorMood.TurnFinished when nowMs - pair.Value.ReceivedMs >= CelebrationMs => pair.Value with { Mood = MonitorMood.Idle },
                    MonitorMood.InputRequested when nowMs - pair.Value.ReceivedMs >= 30_000 => pair.Value with { Mood = MonitorMood.Unknown },
                    _ => pair.Value,
                })).ToArray();
            var current = fresh.Select(pair => pair.State)
                .OrderByDescending(s => Priority(s.Mood))
                .ThenByDescending(s => s.ReceivedMs)
                .FirstOrDefault();
            var view = current?.Mood switch
            {
                MonitorMood.InputRequested => new MonitorView(MonitorMood.InputRequested, "Input requested"),
                MonitorMood.Error => new MonitorView(MonitorMood.Error, "Agent error or timeout"),
                MonitorMood.Working => new MonitorView(MonitorMood.Working, "Agent working"),
                MonitorMood.TurnFinished => new MonitorView(MonitorMood.TurnFinished, "Turn finished"),
                MonitorMood.Idle => new MonitorView(MonitorMood.Idle, "Last turn finished"),
                MonitorMood.Ended => new MonitorView(MonitorMood.Ended, "Session ended"),
                _ => new MonitorView(MonitorMood.Unknown, "Monitoring status unknown"),
            };
            var entries = fresh.Where(pair => !pair.State.Terminal)
                .Select(pair => new MonitorEntry(pair.State.Id, pair.State.Root, pair.Key.AgentId is not null,
                    pair.State.Mood, pair.State.ReceivedMs, pair.State.Workspace))
                .OrderBy(entry => entry.Id).ToArray();
            return new MonitorSummary(view, entries, capacityExceeded);
        }
    }

    private void UpdateWorkspace(MonitorEvent value)
    {
        if (value.Workspace is null) return;
        foreach (var key in sessions.Where(pair => pair.Key.SessionId == value.SessionId &&
                     pair.Value.WorkspaceTimestampMs <= value.TimestampMs).Select(pair => pair.Key).ToArray())
            sessions[key] = sessions[key] with { Workspace = value.Workspace, WorkspaceTimestampMs = value.TimestampMs };
    }

    private static int Priority(MonitorMood mood) => mood switch
    {
        MonitorMood.InputRequested => 6,
        MonitorMood.Error => 5,
        MonitorMood.Working => 4,
        MonitorMood.TurnFinished => 3,
        MonitorMood.Idle => 2,
        MonitorMood.Ended => 1,
        _ => 0,
    };
}
