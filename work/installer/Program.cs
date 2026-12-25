using System;
using System.IO;
using System.Windows.Forms;
using System.Reflection;
using System.Runtime.InteropServices;
[assembly:AssemblyTitle("Rally Xtreme Graphics Setup")]
[assembly:AssemblyDescription("Graphics mod installer and restore utility for Rally Championship Xtreme")]
[assembly:AssemblyVersion("2.5.0.0")]

static class Program {
    [STAThread]
    public static int Main(string[] args){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        try {
            if(args.Length==2 && args[0]=="--icon" &&
                Path.GetFileName(Application.ExecutablePath).Equals("Icon.exe",StringComparison.OrdinalIgnoreCase)){
                SetupForm.WriteIcon(args[1]);return 0;
            }
            if(args.Length==2 && (args[0]=="--install" || args[0]=="--install-georgia" || args[0]=="--restore")){
                Console.WriteLine("Desktop "+Screen.PrimaryScreen.Bounds.Size);
                var engine=new ModEngine(args[1],(n,text)=>Console.WriteLine("{0}% {1}",n,text));
                if(args[0]=="--restore")engine.Restore();
                else engine.Install(args[0]=="--install-georgia");
                return 0;
            }
            string initial=args.Length==1?args[0]:Application.StartupPath;
            Application.Run(new SetupForm(initial));
            return 0;
        } catch(Exception error){
            if(args.Length==2)Console.Error.WriteLine(error);
            else MessageBox.Show(error.Message,"Graphics setup",MessageBoxButtons.OK,MessageBoxIcon.Error);
            return 1;
        }
    }
}
