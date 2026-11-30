# Virtual Volumes FUSE adapter plugin

## General information

This repository contains implementation of an adapter plugin that allows Virtual Volume runtime to expose volumes managed by the runtime in hosting file system. This particular adapter is based on FUSE and requires FUSE or compatible OS-level component available in the system. Linux (FUSE) and MacOS (MacFUSE) platforms are supported.

## Repository structure

### Modules

Repo contains a MSVS solution and standalone C++ interop module.

There are three C# projects in the solution:
- `WW.VV.Adapters.FUSE` implements the adapter itself. Two FUSE-compatible implementations are provided - one based on low-level and one based on high-level API
- `WW.VV.Adapters.FUSE.API` implements extensions to volume configuration builder which allow caller making the mount request to specify this adapter as the one to be used (along with any other adapter-specific configuration)
- `WW.VV.Adapters.FUSE.Common` provides common types to above projects

Standalone interop module handles communication between native FUSE and managed adapter.

### NuGet packages

- `WW.VV.Adapters.FUSE.API` NuGet package is intended to be consumed by callers making mount request(s)
- `WW.VV.Adapters.FUSE` NuGet package is intended to be consumed by test code making use of the adapter outside runtime's plugin framework - see `virtual-volumes-fuse-tests`

### Artifacts

Repository's GitHub releases generally expose two packages:
- Prebuilt versions of interop module (debug/release, Linux/MacOS) that can be used in builds of the solution
- Adapter plugin itself (set of modules) to be used by the Virtual Volumes runtime

## Usage

- Unpack the plugin archive to a folder where application hosting Virtual Volumes runtime expects plugins (e.g. `/Server/Plugins/Adapters`)
- Use extension methods from `VirtualVolumes.Adapters.FUSE.API` in client making the mount request to specify `FUSE` adapter for the volume
- Make the mount request to the application hosting the runtime 