using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows.Forms;

internal static class Play
{
    [DllImport("kernel32.dll")]
    private static extern uint SetErrorMode(uint mode);

    private static readonly string[] Backends = { "vulkan13", "vulkan10", "opengl" };

    private static bool Probe(ProcessStartInfo engine)
    {
        // Suppress missing-driver dialogs for probes only. The child inherits the mode.
        uint previous = SetErrorMode(0x8003);
        try
        {
            engine.Arguments = "--probe-renderer";
            using (Process child = Process.Start(engine))
            {
                if (child.WaitForExit(15000))
                    return child.ExitCode == 0;
                child.Kill();
                return false;
            }
        }
        catch (Win32Exception) { return false; }
        finally
        {
            engine.Arguments = "";
            SetErrorMode(previous);
        }
    }

    private static int Start(string[] args)
    {
        string root = AppDomain.CurrentDomain.BaseDirectory;
        string pak = Path.Combine(root, "main.pak64");
        if (!File.Exists(pak))
            throw new FileNotFoundException("Place main.pak64 next to play.exe.");

        string cpu = Environment.GetEnvironmentVariable("PROCESSOR_ARCHITEW6432")
            ?? Environment.GetEnvironmentVariable("PROCESSOR_ARCHITECTURE");
        string arch;
        if (cpu == "AMD64") arch = "x64";
        else if (cpu == "ARM64") arch = "arm64";
        else throw new PlatformNotSupportedException("Unsupported CPU architecture: " + cpu);

        string dll = Path.Combine(root, "dll", arch);
        Environment.SetEnvironmentVariable("PVZ_BASS_DLL", Path.Combine(dll, "bass.dll"));
        Environment.SetEnvironmentVariable("PVZ_DFU_DLL", Path.Combine(dll, "pvz_dfu.dll"));
        Environment.SetEnvironmentVariable("PATH", dll + ";" + Environment.GetEnvironmentVariable("PATH"));
        Environment.SetEnvironmentVariable("PVZ_RESOURCE_ARCHIVE", pak);
        if (String.IsNullOrEmpty(Environment.GetEnvironmentVariable("PVZ_APPDATA_DIR")))
            Environment.SetEnvironmentVariable("PVZ_APPDATA_DIR", Path.Combine(root, "data"));

        foreach (string backend in Backends)
        {
            if (args.Length > 0 && !String.Equals(args[0], "--" + backend, StringComparison.OrdinalIgnoreCase))
                continue;
            string dir = Path.Combine(root, "bin", arch, backend);
            var engine = new ProcessStartInfo(Path.Combine(dir, "pvz_perf.exe")) {
                UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = dir
            };
            if (!File.Exists(engine.FileName) || (args.Length == 0 && !Probe(engine)))
                continue;
            using (Process game = Process.Start(engine))
            {
                game.WaitForExit();
                return game.ExitCode;
            }
        }
        throw new InvalidOperationException("No compatible renderer found for " + arch +
            ". Available options: --vulkan13, --vulkan10, --opengl.");
    }

    [STAThread]
    private static int Main(string[] args)
    {
        try { return Start(args); }
        catch (Exception error)
        {
            MessageBox.Show(error.Message, "pvz_perf", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }
}
