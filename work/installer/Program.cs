using System;
using System.IO;
using System.Windows.Forms;
using System.Reflection;
using System.Runtime.InteropServices;
[assembly:AssemblyTitle("Rally Championship Xtreme Mod Setup")]
[assembly:AssemblyDescription("Component installer and restore utility for Rally Championship Xtreme")]
[assembly:AssemblyVersion("3.2.7.0")]

static class Program {
    // A standalone Georgian profile can have the controller build without a setup backup.
    internal static bool SupportsControls(string root){
        if(!Directory.Exists(Path.Combine(root,"Data")) || !File.Exists(Path.Combine(root,"rcx8.dll")))return false;
        try {
            using(var game=File.OpenRead(Path.Combine(root,"Rally.exe"))){
                if(game.Length!=851968)return false;
                game.Position=0x110d0; // 2.6 launcher calls the controller poll at 0x445f81.
                return game.ReadByte()==0xe8 && game.ReadByte()==0xac && game.ReadByte()==0x4e &&
                    game.ReadByte()==0x03 && game.ReadByte()==0x00;
            }
        } catch(IOException){return false;}
          catch(UnauthorizedAccessException){return false;}
    }
    internal static void EditControls(string root, IWin32Window owner){
        if(!SupportsControls(root))throw new InvalidOperationException(
            "Choose a game folder with the controller component. To upgrade an older installation, restore the original files and reinstall the mod.");
        using(var editor=new ControlsForm(root)){
            editor.ShowInTaskbar=owner==null;
            editor.StartPosition=owner==null?FormStartPosition.CenterScreen:FormStartPosition.CenterParent;
            editor.ShowDialog(owner);
        }
    }
    [STAThread]
    public static int Main(string[] args){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        bool controls=args.Length>0 && args[0]=="--controls";
        try {
            if(controls){
                if(args.Length!=2 || String.IsNullOrWhiteSpace(args[1]))
                    throw new ArgumentException("Supply the game folder after --controls.");
                EditControls(Path.GetFullPath(args[1]),null);
                return 0;
            }
            if(args.Length==2 && args[0]=="--icon" &&
                Path.GetFileName(Application.ExecutablePath).Equals("Icon.exe",StringComparison.OrdinalIgnoreCase)){
                SetupForm.WriteIcon(args[1]);return 0;
            }
            if(args.Length==3 && args[0]=="--install-parts"){
                new ModEngine(args[1],(n,text)=>Console.WriteLine("{0}% {1}",n,text)).Install(Options.Parse(args[2]));
                return 0;
            }
            if(args.Length==2 && (args[0]=="--install" || args[0]=="--install-georgia" || args[0]=="--restore")){
                Console.WriteLine("Desktop "+Screen.PrimaryScreen.Bounds.Size);
                var engine=new ModEngine(args[1],(n,text)=>Console.WriteLine("{0}% {1}",n,text));
                if(args[0]=="--restore")engine.Restore();
                else engine.Install(args[0]=="--install-georgia"?Parts.All:Parts.Recommended);
                return 0;
            }
            string initial=args.Length==1?args[0]:ModEngine.Discover(Application.StartupPath);
            Application.Run(new SetupForm(initial));
            return 0;
        } catch(Exception error){
            if(args.Length>=2 && !controls)Console.Error.WriteLine(error);
            else MessageBox.Show(error.Message,controls?"Controls":"Graphics setup",MessageBoxButtons.OK,MessageBoxIcon.Error);
            return 1;
        }
    }
}
