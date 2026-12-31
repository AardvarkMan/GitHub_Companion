using System.IO.Pipes;
using System.Text;
using System.Text.Json;

namespace GitHubCompanion;

internal sealed class MonitorListener(MonitoringState state, Action<string> status,
    string pipeName = "GitHubCompanionMonitor") : IDisposable
{
    private readonly CancellationTokenSource stop = new();
    private const int Workers = 32;

    public Task RunAsync() => Task.WhenAll(Enumerable.Range(0, Workers).Select(_ => ListenAsync()));

    private async Task ListenAsync()
    {
        while (!stop.IsCancellationRequested)
        {
            try
            {
                using var pipe = new NamedPipeServerStream(pipeName, PipeDirection.In, Workers,
                    PipeTransmissionMode.Byte, PipeOptions.Asynchronous | PipeOptions.CurrentUserOnly);
                await pipe.WaitForConnectionAsync(stop.Token);
                using var timeout = CancellationTokenSource.CreateLinkedTokenSource(stop.Token);
                timeout.CancelAfter(TimeSpan.FromSeconds(2));
                var data = new List<byte>();
                var buffer = new byte[256];
                int count;
                while ((count = await pipe.ReadAsync(buffer, timeout.Token)) > 0)
                {
                    if (data.Count + count > 2048) throw new InvalidDataException("Hook event too large.");
                    data.AddRange(buffer.AsSpan(0, count).ToArray());
                }
                var value = JsonSerializer.Deserialize<MonitorEvent>(Encoding.UTF8.GetString(data.ToArray()));
                if (value is null || !state.Apply(value, DateTimeOffset.UtcNow.ToUnixTimeMilliseconds()))
                    status("A monitoring event was invalid.");
            }
            catch (OperationCanceledException) when (stop.IsCancellationRequested) { break; }
            catch (Exception ex) when (ex is IOException or JsonException or OperationCanceledException or UnauthorizedAccessException)
            {
                status("Monitoring bridge error: " + ex.GetType().Name);
                try { await Task.Delay(500, stop.Token); }
                catch (OperationCanceledException) when (stop.IsCancellationRequested) { break; }
            }
        }
    }

    public void Dispose() => stop.Cancel();
}
