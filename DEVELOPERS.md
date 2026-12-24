# Factory Sounds integration

## Runtime dependencies

SML `^3.12.1`, FactoryParts `^0.4.1`. See [the dependency manifest](dependencies.json). Engine plugins in the descriptor are supplied by the game environment.

See [FactorySoundPlayback.h](Public/FactorySoundPlayback.h). Obtain UFactorySoundPlayback from the current world. Register an FFactorySoundCue through AddCue, then use AddMachineSound for the machine set. Check both return values. Trigger PlayCommitted with the committed event once, after a successful action. A preview or rejected action should be silent.

Respect SetLocalOptions and release references when the world ends. Test muted audio with captions enabled, repeated events, and a machine shutting down mid-cycle. Provide any required sound assets in your own cooked plugin.

[Browse the public C++ reference headers](Public). These are interface snapshots. The Steam ZIP is a runtime build. For native compilation use matching editor modules and generated headers in your Satisfactory development project. Do not put the reference headers into the game Mods folder.

## Consumer plugin

Add this entry to your .uplugin Plugins array. For C++ add `FactorySounds` to PrivateDependencyModuleNames in Build.cs, or use PublicDependencyModuleNames when exposing its types from your public headers. Declare FactoryParts directly too if you call its API.

```json
{
  "Name": "FactorySounds",
  "Enabled": true,
  "SemVersion": "^0.4.1"
}
```
