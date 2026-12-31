using System.IO.Pipes;
using System.Text;
using System.Text.Json;

try
{
    string kind = args.Length == 1 ? args[0] : "";
    string pipeName = "GitHubCompanionMonitor";
#if DEBUG
    if (args.Length == 2 && args[1].StartsWith("GitHubCompanionTest-", StringComparison.Ordinal) &&
        Guid.TryParseExact(args[1]["GitHubCompanionTest-".Length..], "N", out _))
    {
        kind = args[0];
        pipeName = args[1];
    }
#endif

    var input = new StringBuilder();
    var chars = new char[4096];
    int count;
    while ((count = Console.In.Read(chars, 0, chars.Length)) != 0)
    {
        if (input.Length + count > 1_048_576) throw new InvalidDataException("Hook input too large.");
        input.Append(chars, 0, count);
    }
    var value = HookEventParser.Parse(kind, input.ToString());
    if (value is null) return;
    var payload = JsonSerializer.SerializeToUtf8Bytes(value);
    using var pipe = new NamedPipeClientStream(".", pipeName, PipeDirection.Out);
    pipe.Connect(350);
    pipe.Write(payload);
}
catch (Exception ex) when (ex is IOException or TimeoutException or JsonException or InvalidDataException or UnauthorizedAccessException)
{
    Console.Error.WriteLine("GitHub Companion: monitoring event could not be delivered.");
}
finally
{
    Console.WriteLine("{}");
}
