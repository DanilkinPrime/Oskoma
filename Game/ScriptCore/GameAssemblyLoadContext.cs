using System.Reflection;
using System.Runtime.Loader;

namespace Fractal.ScriptCore
{
    /// <summary>
    /// A collectible load context for the user's compiled game-scripts assembly
    /// (GameScripts.dll). Keeping it collectible is what lets the editor's
    /// "Build &amp; Reload Scripts" rebuild and reload the DLL without restarting,
    /// since the previous context (and its assembly) can be fully unloaded first.
    ///
    /// GameScripts.dll references FractalScriptCore.dll, which is NOT sitting in
    /// AssemblyLoadContext.Default: hostfxr's component-hosting entry point
    /// (load_assembly_and_get_function_pointer) loads it into its own private
    /// "IsolatedComponentLoadContext" instead. So returning null here (the usual
    /// "fall back to Default" pattern from the plugin-loading tutorials) does not
    /// find it - we resolve it explicitly to the exact already-loaded instance
    /// that is hosting this very class.
    /// </summary>
    internal sealed class GameAssemblyLoadContext : AssemblyLoadContext
    {
        private static readonly Assembly ScriptCoreAssembly = typeof(ScriptEngine).Assembly;
        private static readonly string ScriptCoreName = ScriptCoreAssembly.GetName().Name!;

        public GameAssemblyLoadContext() : base(name: "FractalGameScripts", isCollectible: true) { }

        protected override Assembly? Load(AssemblyName assemblyName)
        {
            if (assemblyName.Name == ScriptCoreName)
            {
                return ScriptCoreAssembly;
            }
            return null;
        }
    }
}
