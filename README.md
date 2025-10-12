# Skyrim Cell load Freeze fix Plugin

[nexus](https://www.nexusmods.com/skyrimspecialedition/mods/160704)

## Technical Details

### Deadlock1

﻿Callstacks during freeze state from SE 1.5.97:

Thread1:
```
ntdll.ZwDelayExecution+14
ntdll.RtlDelayExecution+34
kernelbase.SleepEx+91
skyrimse.Mutex::Lock1_140132BD0+8A
skyrimse.FUN_1406d9720+30
skyrimse.FUN_1406d4880+1C8
skyrimse.FUN_1406d3ff0+3FC
skyrimse.Main::sub_1405B3F80+1F
skyrimse.JobList::Process_140C329B0+D1
skyrimse.BSJobs__JobThread::Func1_140C34930+318
skyrimse.StartAddress_0_140C0D680+3D
kernel32.BaseThreadInitThunk+17
ntdll.RtlUserThreadStart+2C
```
Thread2:
```
ntdll.ZwDelayExecution+14
ntdll.RtlDelayExecution+34
kernelbase.SleepEx+91
skyrimse.MutexRW::EnterWriteLock_140C07350+5B
skyrimse.FUN_1406d3480+3B
skyrimse.Actor::sub_1406091C0+28A
skyrimse.FUN_1405cdbf0+190
skyrimse.BSTask::sub_1406929C0+1B
skyrimse.TESObjectREFR::CreateReference+B9
skyrimse.TESDataHandler::FUN_1401703f0+63A
skyrimse.TESObjectCELL::sub_14026A9B0+21B
skyrimse.TESWorldSpace::sub_1402B20E0+1D3
skyrimse.FUN_14024b610+30
skyrimse.CellLoaderTask::sub_14024A480+24
skyrimse.BSTaskManagerThread::Func1_140D2A220+2B0
skyrimse.StartAddress_0_140C0D680+3D
kernel32.BaseThreadInitThunk+17
ntdll.RtlUserThreadStart+2C
```

Thread1 locked stru_142F3B8F0 in FUN_1406d3ff0+39C, try to lock stru_142F3B8E8.
Thread2 locked stru_142F3B8E8 in TESObjectCELL::sub_14026A9B0+15B, try to lock stru_142F3B8F0.

### Deadlock2 (solved in 0.0.4)

﻿Callstacks during freeze state from SE 1.5.97:

Thread:
```
ntdll.ZwDelayExecution+14
ntdll.RtlDelayExecution+34
kernelbase.SleepEx+91
skyrimse.MutexRW::EnterWriteLock_140C07350+5B
skyrimse.FUN_1406d3530+3B
skyrimse.Actor::Func244_1405F0A90+3CE
skyrimse.TESObjectCELL::sub_14027D490+623
skyrimse.Character::sub_1402977D0+438
skyrimse.TESObjectREFR::sub_1405D4090+170
skyrimse.FUN_140645240+C3
skyrimse.Character::sub_1405D6840+576
skyrimse.FUN_1406d4880+1B1
skyrimse.FUN_1406d3ff0+3FC
skyrimse.Main::sub_1405B3F80+1F
skyrimse.JobList::Process_140C329B0+D1
skyrimse.BSJobs__JobThread::Func1_140C34930+318
skyrimse.StartAddress_0_140C0D680+3D
kernel32.BaseThreadInitThunk+17
ntdll.RtlUserThreadStart+2C
```

Thread locked stru_142F3B8F0 for read in FUN_1406d3ff0+39C, try to lock stru_142F3B8F0 for write.

### Requirements
* [XMake](https://xmake.io) [2.8.2+]
* C++23 Compiler (MSVC, Clang-CL)

## Getting Started
```bat
git clone --recurse-submodules https://github.com/GarrixWong/skyrim-freeze-fix
cd skyrim-freeze-fix
```

### Build
To build the project, run the following command:
```bat
xmake build
```

> ***Note:*** *This will generate a `build/windows/` directory in the **project's root directory** with the build output.*

### Build Output (Optional)
If you want to redirect the build output, set one of or both of the following environment variables:

- Path to a Skyrim install folder: `XSE_TES5_GAME_PATH`

- Path to a Mod Manager mods folder: `XSE_TES5_MODS_PATH`

### Project Generation (Optional)
If you want to generate a Visual Studio project, run the following command:
```bat
xmake project -k vsxmake
```

> ***Note:*** *This will generate a `vsxmakeXXXX/` directory in the **project's root directory** using the latest version of Visual Studio installed on the system.*

### Upgrading Packages (Optional)
If you want to upgrade the project's dependencies, run the following commands:
```bat
xmake repo --update
xmake require --upgrade
```

## Documentation
Please refer to the [Wiki](../../wiki/Home) for more advanced topics.
