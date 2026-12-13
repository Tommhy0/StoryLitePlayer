using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;
using System.Runtime.InteropServices;
using System.Reflection;

[assembly: AssemblyTitle("StoryLite")]
[assembly: AssemblyVersion("1.0.0.0")]
internal sealed class Player : Form {
    private readonly WebView2 web = new WebView2();
    private const string Origin = "https://storylite.invalid/";
    private readonly bool test;
    private FormWindowState previous;
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();

    [STAThread]
    static int Main(string[] args) {
        SetProcessDPIAware();
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Player(args.Length == 1 && args[0] == "--self-test"));
        return Environment.ExitCode;
    }
    Player(bool selfTest) {
        test = selfTest;
        Text = "StoryLite";
        StartPosition = FormStartPosition.CenterScreen;
        MinimumSize = new Size(660,440);
        var area = Screen.PrimaryScreen.WorkingArea;
        ClientSize = new Size(Math.Min(1280,area.Width*9/10),Math.Min(760,area.Height*9/10));
        BackColor = Color.AliceBlue;
        web.Dock = DockStyle.Fill;
        Controls.Add(web);
        if(test) { Opacity=0; ShowInTaskbar=false; Environment.ExitCode=2; }
        Load += Start;
    }
    private async void Start(object sender, EventArgs args) {
        try {
            string dir = Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"web");
            if (!File.Exists(Path.Combine(dir,"index.html"))) throw new FileNotFoundException("Missing web/index.html");
            string profile = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"StoryLite","WebView2");
            var env = await CoreWebView2Environment.CreateAsync(null,profile);
            await web.EnsureCoreWebView2Async(env);
            var core = web.CoreWebView2;
            core.SetVirtualHostNameToFolderMapping("storylite.invalid",dir,CoreWebView2HostResourceAccessKind.Deny);
            core.Settings.AreHostObjectsAllowed=false;
            core.Settings.IsWebMessageEnabled=false;
            core.Settings.IsPasswordAutosaveEnabled=false;
            core.Settings.IsGeneralAutofillEnabled=false;
            core.Settings.AreDefaultContextMenusEnabled=false;
            core.Settings.AreDevToolsEnabled=false;
            core.NavigationStarting += (s,e)=> { if(e.Uri!=Origin+"index.html")e.Cancel=true; };
            core.NewWindowRequested += (s,e)=>e.Handled=true;
            core.PermissionRequested += (s,e)=>e.State=CoreWebView2PermissionState.Deny;
            core.DownloadStarting += (s,e)=>{
                e.Cancel=true;
                if (!e.DownloadOperation.Uri.StartsWith("blob:"+Origin,StringComparison.Ordinal)
                    || !e.ResultFilePath.EndsWith(".slstory",StringComparison.OrdinalIgnoreCase)) return;
                var wait=e.GetDeferral();
                BeginInvoke((Action)delegate {
                    try {
                        using (var dialog=new SaveFileDialog()) {
                            dialog.FileName=Path.GetFileName(e.ResultFilePath);
                            dialog.Filter="StoryLite (*.slstory)|*.slstory";
                            if (dialog.ShowDialog(this)==DialogResult.OK && dialog.FileName.EndsWith(".slstory",StringComparison.OrdinalIgnoreCase)) {
                                e.ResultFilePath=dialog.FileName;
                                e.Handled=true;
                                e.Cancel=false;
                            }
                        }
                    } finally { wait.Complete(); }
                });
            };
            core.ContainsFullScreenElementChanged += delegate {
                if(core.ContainsFullScreenElement) {
                    previous=WindowState;
                    WindowState=FormWindowState.Normal;
                    FormBorderStyle=FormBorderStyle.None;
                    WindowState=FormWindowState.Maximized;
                } else {
                    FormBorderStyle=FormBorderStyle.Sizable;
                    WindowState=previous;
                }
            };
            if(test) core.NavigationCompleted += async (s,e)=>{
                string result=await core.ExecuteScriptAsync("typeof StoryFormat==='object' && typeof addBooks==='function' && !!document.getElementById('drop') && !!window.theatre");
                Environment.ExitCode=(result=="true" && e.IsSuccess)?0:1;
                Close();
            };
            core.Navigate(Origin+"index.html");
        } catch(Exception ex) {
            if(!test)MessageBox.Show("Install Microsoft Edge WebView2 Runtime and check the program directory.\n"+ex.Message,Text);
            Environment.ExitCode=3;
            Close();
        }
    }
}
