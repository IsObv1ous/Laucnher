# Project launcher policy

This fork can be built as a locked distribution for a single Minecraft project. The
policy is embedded into the launcher from `launcher/resources/project-policy.json`.
It is not stored in the user's settings, so a normal launcher setting cannot turn
it off.

## Enable the policy

Set `enabled` to `true`, choose the exact Forge version if desired, and list every
jar that is shipped by the project:

```json
{
    "enabled": true,
    "minecraftVersion": "1.21.1",
    "modLoader": "forge",
    "forgeVersion": "51.0.33",
    "mods": [
        {
            "id": "example-mod",
            "fileName": "example-mod-1.0.0.jar",
            "sha256": "replace-with-the-64-character-sha256"
        }
    ]
}
```

`forgeVersion` may be an empty string when every Forge build for Minecraft 1.21.1
is acceptable. For a reproducible distribution, pin it to the exact Forge build
used by the project.

Generate a fingerprint on Linux or macOS with:

```sh
sha256sum example-mod-1.0.0.jar
```

On Windows PowerShell:

```powershell
(Get-FileHash .\example-mod-1.0.0.jar -Algorithm SHA256).Hash.ToLower()
```

The file name and SHA-256 must both match. A file with a different hash is blocked
even if it has the same name. Disabled files (`.jar.disabled`) are checked against
the corresponding `.jar` entry as well.

## What is enforced

When the policy is enabled:

- launches with a Minecraft version other than `1.21.1` are stopped;
- a loader other than Forge, or more than one loader, is stopped;
- an optional exact Forge version is enforced;
- unknown or modified files in `mods`, `coremods`, `nilmods`, and `jarmods` stop the launch;
- local mod drops and the generic mod download/update actions are disabled;
- the generic instance import/create action is disabled;
- version/component editing actions are disabled.

The check runs immediately before the game process is started, so it also covers
files copied directly into an instance folder or an instance imported from an
external pack.

## Important security limitation

A client-side launcher cannot be an authoritative anti-cheat boundary: a user who
controls the computer can replace the launcher binary, edit the embedded resource,
or start Forge directly. For multiplayer enforcement, perform the same allow-list
check on the server (or ship the game as a signed distribution and verify the
signature server-side). The launcher policy is intended to provide a controlled,
clear project distribution for ordinary players, not to replace server-side
validation.
