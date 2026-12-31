using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using Microsoft.Win32.SafeHandles;

namespace GitHubCompanion;

internal enum HookState { NotInstalled, Current, Previous, PreviousHelperMissing, CurrentHelperMissing, Conflict, Invalid, RecoveryNeeded, Unavailable }

internal sealed record HookInspection(HookState State, string Path, string? RegisteredHelper, bool CurrentHelperExists,
    byte[]? Content = null, string? Detail = null);

internal static class HookRegistration
{
    private static readonly string[] Events =
        ["sessionStart", "userPromptSubmitted", "postToolUse", "agentStop", "sessionEnd", "errorOccurred", "notification"];
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);
    private const string FileName = "github-companion.json";

    internal static string PersonalDirectory()
    {
        string? home = Environment.GetEnvironmentVariable("COPILOT_HOME");
        return System.IO.Path.Combine(string.IsNullOrWhiteSpace(home)
            ? System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".copilot")
            : home, "hooks");
    }

    internal static string RepositoryDirectory(string root) => System.IO.Path.Combine(root, ".github", "hooks");

    internal static byte[] Build(string helper)
    {
        var hooks = new Dictionary<string, object>();
        foreach (var name in Events)
            hooks[name] = new[] { new { type = "command", exec = helper, args = new[] { name }, timeoutSec = 3 } };
        return Encoding.UTF8.GetBytes(JsonSerializer.Serialize(new { version = 1, hooks }, new JsonSerializerOptions { WriteIndented = true }));
    }

    internal static HookInspection Inspect(string directory, string currentHelper)
    {
        string path = System.IO.Path.Combine(directory, FileName);
        bool helperExists = File.Exists(currentHelper);
        try
        {
            if (Directory.Exists(directory) && Directory.EnumerateFiles(directory, "github-companion.*.backup").Any())
                return new(HookState.RecoveryNeeded, path, null, helperExists, Detail: "A previous update left a backup; inspect it before changing this registration.");
            using var file = LockedFile.Open(path, exclusive: false);
            byte[] content = file.Read();
            string json;
            try { json = StrictUtf8.GetString(content); }
            catch (DecoderFallbackException) { return new(HookState.Invalid, path, null, helperExists); }
            string? helper;
            JsonDocument doc;
            try { doc = JsonDocument.Parse(json); }
            catch (JsonException) { return new(HookState.Invalid, path, null, helperExists); }
            try
            {
                using (doc)
                {
                    var root = doc.RootElement;
                    helper = root.GetProperty("hooks").GetProperty("sessionStart")[0].GetProperty("exec").GetString();
                }
            }
            catch (Exception ex) when (ex is KeyNotFoundException or InvalidOperationException or IndexOutOfRangeException)
            {
                return new(HookState.Conflict, path, null, helperExists);
            }
            if (string.IsNullOrWhiteSpace(helper) || !System.IO.Path.IsPathFullyQualified(helper) ||
                !string.Equals(System.IO.Path.GetFileName(helper), "GitHubCompanion.Hook.exe", StringComparison.OrdinalIgnoreCase) ||
                !content.AsSpan().SequenceEqual(Build(helper)))
                return new(HookState.Conflict, path, null, helperExists);
            bool current = string.Equals(System.IO.Path.GetFullPath(helper), System.IO.Path.GetFullPath(currentHelper), StringComparison.OrdinalIgnoreCase);
            var state = current ? helperExists ? HookState.Current : HookState.CurrentHelperMissing :
                File.Exists(helper) ? HookState.Previous : HookState.PreviousHelperMissing;
            return new(state, path, helper, helperExists, content);
        }
        catch (FileNotFoundException) { return new(HookState.NotInstalled, path, null, helperExists); }
        catch (DirectoryNotFoundException) { return new(HookState.NotInstalled, path, null, helperExists); }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or Win32Exception or ArgumentException or NotSupportedException)
        {
            return new(HookState.Unavailable, path, null, helperExists, Detail: ex.Message);
        }
    }

    internal static string Install(HookInspection inspected, string currentHelper, Action? afterBackup = null)
    {
        if (!File.Exists(currentHelper)) throw new IOException("The current Companion hook helper is missing; reinstall the app.");
        if (inspected.State == HookState.Current) return "Personal or repository hooks are already enabled.";
        if (inspected.State is not (HookState.NotInstalled or HookState.Previous or HookState.PreviousHelperMissing))
            throw new InvalidOperationException("The registration cannot be safely changed in its current state.");
        string directory = System.IO.Path.GetDirectoryName(inspected.Path)!;
        Directory.CreateDirectory(directory);
        string suffix = Guid.NewGuid().ToString("N");
        string stagedPath = System.IO.Path.Combine(directory, $"github-companion.{suffix}.pending");
        string backupPath = System.IO.Path.Combine(directory, $"github-companion.{suffix}.backup");
        using var staged = LockedFile.Create(stagedPath);
        bool published = false;
        try
        {
            staged.Write(Build(currentHelper));
            if (inspected.State == HookState.NotInstalled)
            {
                staged.Rename(inspected.Path);
                published = true;
                return "Hooks enabled. Start or resume a supported session.";
            }

            using var old = LockedFile.Open(inspected.Path, exclusive: true);
            if (inspected.Content is null || !old.Read().AsSpan().SequenceEqual(inspected.Content))
                throw new IOException("The hook file changed after it was checked; no update was made.");
            old.Rename(backupPath);
            try
            {
                afterBackup?.Invoke();
                staged.Rename(inspected.Path);
                published = true;
            }
            catch (Exception ex) when (ex is IOException or Win32Exception)
            {
                try { old.Rename(inspected.Path); }
                catch (Exception restore) when (restore is IOException or Win32Exception)
                {
                    throw new IOException($"The update was not installed. The original is preserved at {backupPath}; restore it after resolving the conflict.", restore);
                }
                throw new IOException("The update could not be installed; the original registration was restored.", ex);
            }
            try { old.DeleteOnClose(); }
            catch (Win32Exception ex)
            {
                return $"Hooks updated, but the original backup remains at {backupPath} (Windows error {ex.NativeErrorCode}); inspect and remove it manually.";
            }
            return "Hooks updated. Start or resume a supported session.";
        }
        catch (Exception original)
        {
            if (!published)
            {
                try { staged.DeleteOnClose(); }
                catch (Win32Exception cleanup)
                {
                    throw new IOException($"The update failed and its inactive staging file remains at {stagedPath}. Original error: {original.Message}",
                        new AggregateException(original, cleanup));
                }
            }
            throw;
        }
    }

    internal static string Remove(HookInspection inspected)
    {
        if (inspected.State == HookState.NotInstalled) return "Companion hooks are not installed.";
        if (inspected.State is not (HookState.Current or HookState.CurrentHelperMissing or HookState.Previous or HookState.PreviousHelperMissing))
            throw new InvalidOperationException("The registration cannot be safely removed in its current state.");
        using var file = LockedFile.Open(inspected.Path, exclusive: true);
        if (inspected.Content is null || !file.Read().AsSpan().SequenceEqual(inspected.Content))
            throw new IOException("The hook file changed after it was checked; it was not removed.");
        file.DeleteOnClose();
        return "Companion hooks removed.";
    }

    private sealed class LockedFile : IDisposable
    {
        private readonly FileStream stream;
        private LockedFile(FileStream stream) => this.stream = stream;

        internal static LockedFile Open(string path, bool exclusive) =>
            CreateHandle(path, 0x80000000u | (exclusive ? 0x00010000u : 0u),
                exclusive ? 0u : 7u, 3u, FileAccess.Read);
        internal static LockedFile Create(string path) => CreateHandle(path, 0x40000000u | 0x00010000u, 0u, 1u, FileAccess.Write);

        private static LockedFile CreateHandle(string path, uint access, uint share, uint disposition, FileAccess streamAccess)
        {
            var handle = CreateFile(path, access, share, IntPtr.Zero, disposition, 0x00200000u | 0x80000000u, IntPtr.Zero);
            if (handle.IsInvalid)
            {
                int error = Marshal.GetLastWin32Error();
                handle.Dispose();
                if (error == 2) throw new FileNotFoundException("Hook file not found.", path);
                if (error == 3) throw new DirectoryNotFoundException("Hook directory not found.");
                throw new Win32Exception(error);
            }
            if (!GetFileInformationByHandle(handle, out var information))
            {
                int error = Marshal.GetLastWin32Error(); handle.Dispose(); throw new Win32Exception(error);
            }
            if ((information.Attributes & (0x10u | 0x400u)) != 0)
            {
                handle.Dispose();
                throw new IOException("Hook files must be ordinary files, not directories or links.");
            }
            try { return new LockedFile(new FileStream(handle, streamAccess)); }
            catch { handle.Dispose(); throw; }
        }

        internal byte[] Read()
        {
            if (stream.Length > 65536) throw new IOException("Hook file is too large to inspect safely.");
            byte[] bytes = new byte[checked((int)stream.Length)];
            stream.ReadExactly(bytes);
            return bytes;
        }

        internal void Write(byte[] data) { stream.Write(data); stream.Flush(true); }

        internal void Rename(string path)
        {
            byte[] name = Encoding.Unicode.GetBytes(System.IO.Path.GetFullPath(path));
            int offset = Marshal.OffsetOf<RenameInfo>(nameof(RenameInfo.FileName)).ToInt32();
            int size = offset + name.Length + 2;
            IntPtr buffer = Marshal.AllocHGlobal(size);
            try
            {
                for (int i = 0; i < size; i++) Marshal.WriteByte(buffer, i, 0);
                Marshal.WriteInt32(buffer, Marshal.OffsetOf<RenameInfo>(nameof(RenameInfo.FileNameLength)).ToInt32(), name.Length);
                Marshal.Copy(name, 0, IntPtr.Add(buffer, offset), name.Length);
                if (!SetFileInformationByHandle(stream.SafeFileHandle, 3, buffer, (uint)size))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), $"Could not move the registration to {path}.");
            }
            finally { Marshal.FreeHGlobal(buffer); }
        }

        internal void DeleteOnClose()
        {
            IntPtr buffer = Marshal.AllocHGlobal(1);
            try
            {
                Marshal.WriteByte(buffer, 1);
                if (!SetFileInformationByHandle(stream.SafeFileHandle, 4, buffer, 1))
                    throw new Win32Exception(Marshal.GetLastWin32Error());
            }
            finally { Marshal.FreeHGlobal(buffer); }
        }

        public void Dispose() => stream.Dispose();
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct RenameInfo { public byte ReplaceIfExists; public IntPtr RootDirectory; public uint FileNameLength; public char FileName; }
    [StructLayout(LayoutKind.Sequential)]
    private struct FileInformation
    {
        public uint Attributes;
        public System.Runtime.InteropServices.ComTypes.FILETIME CreationTime, LastAccessTime, LastWriteTime;
        public uint VolumeSerialNumber, FileSizeHigh, FileSizeLow, NumberOfLinks, FileIndexHigh, FileIndexLow;
    }
    [DllImport("kernel32.dll", EntryPoint = "CreateFileW", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern SafeFileHandle CreateFile(string path, uint access, uint share, IntPtr security, uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool GetFileInformationByHandle(SafeFileHandle file, out FileInformation information);
    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetFileInformationByHandle(SafeFileHandle file, int infoClass, IntPtr info, uint size);
}
