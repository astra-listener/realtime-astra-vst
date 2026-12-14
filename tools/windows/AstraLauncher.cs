using System;
using System.IO;
using System.Windows.Forms;
using System.Drawing;
using System.Diagnostics;
using System.Text;
using System.Security.Cryptography;

internal static class AstraLauncher
{
    const string Title = "Cubase with Astra";
    const string Variable = "OPENAI_API_KEY";
    static readonly string Folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "AstraListener");
    static readonly string KeyFile = Path.Combine(Folder, "openai.dpapi");
    // The installer binds one chosen executable. Launch arguments cannot redirect the key.
    static readonly string Cubase = Installation.Cubase;

    static string LoadKey(string file)
    {
        byte[] plain = ProtectedData.Unprotect(File.ReadAllBytes(file), null, DataProtectionScope.CurrentUser);
        try { return Encoding.UTF8.GetString(plain); }
        finally { Array.Clear(plain, 0, plain.Length); }
    }

    static void SaveKey(string file, string key)
    {
        byte[] plain = Encoding.UTF8.GetBytes(key);
        string temp = file + "." + Guid.NewGuid().ToString("N");
        try {
            File.WriteAllBytes(temp, ProtectedData.Protect(plain, null, DataProtectionScope.CurrentUser));
            if (LoadKey(temp) != key) throw new CryptographicException();
            if (File.Exists(file)) File.Replace(temp, file, null);
            else File.Move(temp, file);
        }
        finally {
            Array.Clear(plain, 0, plain.Length);
            File.Delete(temp);
        }
    }

    static ProcessStartInfo LaunchInfo(string exe, string key)
    {
        var info = new ProcessStartInfo(exe);
        info.UseShellExecute = false;
        info.WorkingDirectory = Path.GetDirectoryName(exe);
        info.EnvironmentVariables[Variable] = key;
        return info;
    }

    static string Prompt(bool manage)
    {
        using (var form = new Form()) {
            form.Text = Title;
            form.StartPosition = FormStartPosition.CenterScreen;
            form.FormBorderStyle = FormBorderStyle.FixedDialog;
            form.MinimizeBox = form.MaximizeBox = false;
            form.Font = SystemFonts.MessageBoxFont;
            form.ClientSize = new Size(490, 198);
            if (File.Exists(Cubase)) form.Icon = Icon.ExtractAssociatedIcon(Cubase);
            var label = new Label { Left=18, Top=16, Width=456, Height=22, Text="Paste your OpenAI API key" };
            var field = new TextBox { Left=18, Top=42, Width=454, UseSystemPasswordChar=true, TabIndex=0 };
            var note = new Label { Left=18, Top=80, Width=455, Height=58,
                Text="Saved with Windows encryption for this user. Cubase, its plug-ins and child processes may read the key. Only use trusted software." };
            var save = new Button { Left=240, Top=148, Width=130, Height=32, Text=manage?"Save key":"Save and launch", DialogResult=DialogResult.OK, Enabled=false };
            var cancel = new Button { Left=380, Top=148, Width=92, Height=32, Text="Cancel", DialogResult=DialogResult.Cancel };
            var forget = new Button { Left=18, Top=148, Width=115, Height=32, Text="Forget key", Visible=manage && File.Exists(KeyFile), DialogResult=DialogResult.Yes };
            field.TextChanged += delegate { var s=field.Text.Trim(); save.Enabled=s.Length>0 && !Array.Exists(s.ToCharArray(), char.IsWhiteSpace); };
            form.Controls.AddRange(new Control[]{label, field, note, save, cancel, forget});
            form.AcceptButton=save;
            form.CancelButton=cancel;
            var result=form.ShowDialog();
            if (result==DialogResult.Yes && MessageBox.Show("Remove the saved key from this PC? Restart Cubase to clear its existing copy.",Title,MessageBoxButtons.YesNo)==DialogResult.Yes) {
                File.Delete(KeyFile);
            }
            if (result!=DialogResult.OK) return null;
            string key=field.Text.Trim();
            field.Clear();
            SaveKey(KeyFile,key);
            return key;
        }
    }

    static int Test()
    {
        string file=Path.Combine(Path.GetTempPath(),Guid.NewGuid().ToString("N")+".dpapi");
        try {
            string before=Environment.GetEnvironmentVariable(Variable);
            const string key="launcher-test-only";
            SaveKey(file, "temporary-test");
            SaveKey(file, key);
            if (LoadKey(file)!=key || Encoding.ASCII.GetString(File.ReadAllBytes(file)).Contains(key)) return 2;
            var info=LaunchInfo(Application.ExecutablePath,LoadKey(file));
            info.Arguments="--probe";
            using (var process=Process.Start(info)) {
                if (!process.WaitForExit(10000) || process.ExitCode!=0) return 3;
            }
            return Environment.GetEnvironmentVariable(Variable)==before ? 0 : 4;
        } finally { File.Delete(file); }
    }

    [STAThread]
    static int Main(string[] args)
    {
        if (args.Length==1 && args[0]=="--probe") return Environment.GetEnvironmentVariable(Variable)=="launcher-test-only" ? 0 : 1;
        if (args.Length==1 && args[0]=="--test") return Test();
        Application.EnableVisualStyles();
        try {
            if (args.Length==1 && args[0]=="--manage") { Prompt(true); return 0; }
            if (args.Length!=0) return 1;
            if (!File.Exists(Cubase)) { MessageBox.Show("Cubase was not found at "+Cubase,Title); return 1; }
            if (Process.GetProcessesByName(Path.GetFileNameWithoutExtension(Cubase)).Length>0) {
                MessageBox.Show("Close Cubase first, then open this shortcut again so Cubase receives the key.",Title);
                return 0;
            }
            string key=null;
            if (File.Exists(KeyFile)) {
                try { key=LoadKey(KeyFile); }
                catch (CryptographicException) { MessageBox.Show("Windows could not decrypt this key. Enter it again to replace the saved copy.",Title); }
            }
            if (string.IsNullOrWhiteSpace(key)) key=Prompt(false);
            if (key!=null) Process.Start(LaunchInfo(Cubase,key));
            return 0;
        } catch (Exception ex) {
            MessageBox.Show("Could not complete the operation. "+ex.GetType().Name+". Check the launcher folder and Cubase installation.",Title);
            return 1;
        }
    }
}
