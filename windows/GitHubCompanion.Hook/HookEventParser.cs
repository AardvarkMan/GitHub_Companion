using System.Text.Json;
using System.Text;

internal sealed record HookEvent(string SessionId, string Kind, long TimestampMs,
    string? Reason, bool IsSubagent, string? AgentId, string? Workspace = null);

internal static class HookEventParser
{
    public static HookEvent? Parse(string kind, string input)
    {
        if (kind is not ("sessionStart" or "userPromptSubmitted" or "postToolUse" or
            "agentStop" or "sessionEnd" or "errorOccurred" or "notification"))
            throw new InvalidDataException("Unsupported hook event.");

        using var document = JsonDocument.Parse(input);
        var root = document.RootElement;
        if (root.ValueKind != JsonValueKind.Object ||
            !root.TryGetProperty("sessionId", out var id) || id.ValueKind != JsonValueKind.String ||
            !root.TryGetProperty("timestamp", out var timestamp) || timestamp.ValueKind != JsonValueKind.Number ||
            !timestamp.TryGetInt64(out long time))
            throw new InvalidDataException("Invalid hook input.");

        string? reason = null;
        if (kind == "notification")
        {
            if (!root.TryGetProperty("notification_type", out var type) || type.ValueKind != JsonValueKind.String)
                throw new InvalidDataException("Invalid notification.");
            reason = type.GetString();
            if (reason is not ("permission_prompt" or "elicitation_dialog")) return null;
            kind = "inputRequested";
        }
        else if (kind == "sessionEnd" && root.TryGetProperty("reason", out var end) &&
                 end.ValueKind == JsonValueKind.String)
        {
            reason = end.GetString();
        }

        string? session = id.GetString();
        string? agentId = root.TryGetProperty("agentId", out var agent) && agent.ValueKind == JsonValueKind.String
            ? agent.GetString() : null;
        if (string.IsNullOrWhiteSpace(session) || session.Length > 128 ||
            (reason is not null && reason.Length > 64) || agentId?.Length > 128)
            throw new InvalidDataException("Invalid hook fields.");
        if (string.IsNullOrWhiteSpace(agentId)) agentId = null;
        string? workspace = root.TryGetProperty("cwd", out var cwd) && cwd.ValueKind == JsonValueKind.String
            ? WorkspaceBasename(cwd.GetString()) : null;
        return new HookEvent(session, kind, time, reason, agentId is not null, agentId, workspace);
    }

    private static string? WorkspaceBasename(string? path)
    {
        if (string.IsNullOrWhiteSpace(path) || path.Length > 4096) return null;
        string trimmed = path.TrimEnd('\\', '/');
        int separator = trimmed.LastIndexOfAny(['\\', '/']);
        string name = trimmed[(separator + 1)..];
        if (name.Length == 0 || name is "." or ".." || (name.Length == 2 && name[1] == ':')) return null;
        var result = new StringBuilder(16);
        foreach (var rune in name.EnumerateRunes())
        {
            if (result.Length == 16) break;
            result.Append(rune.Value is >= 32 and <= 126 && rune.Value != ':' ? (char)rune.Value : '?');
        }
        string label = result.ToString().Trim();
        return label.Length == 0 ? null : label;
    }
}
