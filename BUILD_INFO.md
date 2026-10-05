# True Cone Shouts 1.4.1 build information

Prepared 2026-10-02 from the author's TrueConeShouts commit
`15b80c65d37c33068eeabd3c03a86d7a0cce607b`, with the release changes included
in this package. The earlier unpublished 1.4.0 compatibility attempt was found
in the 2026-08-26 local session record.

Target: Steam Skyrim 1.7.104.0, SKSE64 2.3.1, Address Library v13 with its
1.7.104 database. The DLL uses CommonLibSSE-NG 10.0.1 tag `v10.0.1`, commit
`de1ca9826919d04649e21e93358d7313459e0a68`, built from source with the same
MSVC toolset as the plugin. The newer published prebuilt archive was not used
because its MSVC 19.51 toolset differs from the installed MSVC 19.44.

- Visual Studio 2022 Build Tools / MSVC 19.44.35227, x64 Release, C++23.
- Windows SDK 10.0.26100.0; dynamic Microsoft CRT (`/MD`).
- CommonLib flags: SE ON, AE ON, VR OFF, Xbyak OFF, patch safety ON,
  IPO OFF, unit tests OFF. The plugin installs vtable hooks; it does not use trampoline
  branch patches. Unsupported runtimes return before either hook is written.
- fmt 12.1.0, spdlog 1.16.0, rapidcsv 8.90, DirectXTK 2025-10-27,
  DirectXMath 2025-04-03 from vcpkg `x64-windows-static-md` packages.
- CommonLib patch-safety decoder: MinHook hde64 source, v1.3.4.
- Optional SoulTearCone builder/verifier: .NET 9, pinned
  Mutagen.Bethesda.Skyrim 0.53.1; built from legally installed Skyrim 1.7.104
  masters. No game master or replacement NIF is distributed.

Complete corresponding project and dependency source is published at
https://github.com/dickmna/TrueConeShouts. Player packages link the matching
GitHub commit and include the required license texts. Dependencies are included
in this repository under `dependencies/` with their original upstream licenses.

Validation: Release compilation, PE x64 exports and SKSE metadata, optional
ESP binary records, both FOMOD choices, and package hashes. The runtime has not
been tested in a running Skyrim session. No gameplay or visual validation claim
is made from compilation alone.
