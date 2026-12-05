# Getting Started with EIE

[TOC]

## Introduction

This module describes the software you need to install for the EIE program. All of it is freeware or free and open source software.

There are separate install instructions for Windows, macOS, and Linux. Follow the instructions for your OS **carefully**, one step at a time, to make sure your setup works. If a step fails, check [Troubleshooting](#troubleshooting) before moving on.

> **Important:** Zephyr does not support spaces anywhere in the path to your workspace. Paths like `C:\Users\Jane Doe\...` or `~/Personal Projects/...` cause confusing build errors later on (see [Build Fails Because the Workspace Path Contains Spaces](#build-fails-because-the-workspace-path-contains-spaces)). Choose a workspace location with no spaces in it before you start.

## GitHub Setup

Complete this section before starting the OS-specific setup.

1. If you don't already have one, create a GitHub account. It is strongly recommended that you use a professional (but non-school) email address, and that you link your GitHub account on your resume.
2. Go to the [eie_nrf52840](https://github.com/eiefirmware/eie_nrf52840) repository.
3. Above the **About** information, there is a dropdown labelled **Fork**. Open the dropdown and click **Create a new fork**. This creates your own copy of the repository to work in.
4. Choose a descriptive name for the repository and click **Create fork** in the bottom right. You can leave the name as the default `eie_nrf52840` if you like.

## Windows

<details>

<summary>Windows Install Instructions...</summary>

> **Note:** Most Windows setup problems come from a tool that installed fine but isn't on your `PATH`. Step 4 checks for this. Please don't skip it.

1. Open the **Windows Terminal** application. If you don't have it, install it from the [Microsoft Store](https://apps.microsoft.com/detail/9n0dx20hk701).
2. Check that winget is installed by running `winget --help`. If it is installed, help text for the Windows Package Manager appears. If not, install [winget](https://aka.ms/getwinget).
3. Use winget to install the dependencies:

   ```powershell
   winget install Kitware.CMake Ninja-build.Ninja oss-winget.gperf Python.Python.3.12 Git.Git oss-winget.dtc JernejSimoncic.Wget 7zip.7zip NordicSemiconductor.nrfutil
   ```

4. **Close Windows Terminal completely and open it again.** Programs only pick up `PATH` changes when they start, so the terminal you installed from won't see the new tools. Then check that every tool can be found:

   ```powershell
   cmake --version
   ninja --version
   gperf --version
   dtc --version
   wget.exe --version
   7z
   python --version
   git --version
   nrfutil --version
   ```

   - Every command should print a version number or help text.
   - Type `wget.exe`, not just `wget`. In Windows PowerShell, `wget` is a built-in alias for `Invoke-WebRequest`, which hides the real wget. That alias doesn't matter to Zephyr, which looks for `wget.exe` directly, but it makes plain `wget --version` fail with a confusing error.
   - `python --version` should print **3.10 or newer**.
   - If **any** command prints `... is not recognized as the name of a cmdlet, function, script file, or operable program`, the tool is installed but not on your `PATH`. Follow [Windows: Tools Installed but Not Found](#windows-tools-installed-but-not-found) before continuing. If you skip this, later steps fail with confusing errors (for example `west zephyr-export` reports that CMake isn't installed, or `west sdk install` asks for `wget`).

5. Download the latest [J-Link installer](https://www.segger.com/downloads/jlink/) and run it:
   - Start the setup process.
   - Make sure the **Install Legacy USB Driver** checkbox is checked.
   - Finish the setup process.
6. Open a **Git Bash** tab in Windows Terminal (use the dropdown arrow next to the new tab button). All remaining steps are run in Git Bash.
7. Install the nRF device tools: `nrfutil install device`
8. Change to the root of your C: drive: `cd /c/`
   - We use `C:\zephyr-projects` instead of your user folder because many Windows usernames contain a space (for example `C:\Users\Jane Doe`), and Zephyr can't build from a path with spaces in it.
   - Any other location works too, as long as **no folder in the path contains a space**. Avoid OneDrive-synced folders such as Desktop or Documents if OneDrive backup is turned on.
9. Create a directory for your Zephyr projects: `mkdir zephyr-projects`
10. Move into it: `cd zephyr-projects`
11. Create a Python virtual environment: `python -m venv .venv`
12. Activate the virtual environment: `source .venv/Scripts/activate`
13. Install west: `pip install west`
14. Go to the repository you forked during [GitHub Setup](#github-setup), click the green **Code** button, and copy the **HTTPS** URL. Depending on what you named the repository, it should look something like `https://github.com/<your account>/eie_nrf52840.git`. **DO NOT DOWNLOAD THE CODE AS A ZIP.**
15. Clone the EIE source code, using the URL from the previous step: `west init -m <your repo URL>`
16. Run `ls`. You should see your cloned repository.
17. Move into the cloned repository: `cd <your repo name>`
18. Fetch Zephyr and its modules: `west update`
19. Create the files CMake needs to find Zephyr: `west zephyr-export`
20. Install the Python packages west needs: `west packages pip --install`
21. Install the ARM toolchain: `west sdk install --toolchains arm-zephyr-eabi`
22. Continue to [Building and Flashing the Board](#building-and-flashing-the-board).

</details>

## macOS

<details>

<summary>Mac Install Instructions...</summary>

1. Open a terminal.
2. Install Homebrew:

   ```bash
   /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
   ```

3. Add Homebrew to your `PATH`. Click the Apple menu and choose **About This Mac** to see which chip your Mac has.
   - **Apple silicon (M1 or newer):**

     ```bash
     (echo; echo 'eval "$(/opt/homebrew/bin/brew shellenv)"') >> ~/.zprofile && source ~/.zprofile
     ```

   - **Intel:**

     ```bash
     (echo; echo 'eval "$(/usr/local/bin/brew shellenv)"') >> ~/.zprofile && source ~/.zprofile
     ```

4. Use Homebrew to install the dependencies:

   ```bash
   brew install cmake ninja gperf python3 python-tk ccache qemu dtc libmagic wget openocd
   ```

5. Add Homebrew's Python to your `PATH`:

   ```bash
   (echo; echo 'export PATH="'$(brew --prefix)'/opt/python/libexec/bin:$PATH"') >> ~/.zprofile && source ~/.zprofile
   ```

6. Download the latest [J-Link installer](https://www.segger.com/downloads/jlink/) and run through the setup process.
7. Download [nRF Util](https://www.nordicsemi.com/Products/Development-tools/nRF-Util).
8. Change to your Downloads folder: `cd ~/Downloads`
9. Make nrfutil executable: `chmod +x nrfutil`
10. Make sure `~/.local/bin` exists and is on your `PATH`. Skip this step if you've done it before.

    ```bash
    mkdir -p ~/.local/bin
    echo 'export PATH="$PATH:$HOME/.local/bin"' >> ~/.zprofile && source ~/.zprofile
    ```

11. Move nrfutil into it: `mv nrfutil ~/.local/bin/`
12. Open a new terminal.
13. Install the nRF device tools: `nrfutil install device`
14. Change to your home directory: `cd ~`
15. Create a directory for your Zephyr projects: `mkdir zephyr-projects`
16. Move into it: `cd zephyr-projects`
17. Create a Python virtual environment: `python -m venv .venv`
18. Activate the virtual environment: `source .venv/bin/activate`
19. Install west: `pip install west`
20. Go to the repository you forked during [GitHub Setup](#github-setup), click the green **Code** button, and copy the **HTTPS** URL. Depending on what you named the repository, it should look something like `https://github.com/<your account>/eie_nrf52840.git`. **DO NOT DOWNLOAD THE CODE AS A ZIP.**
21. Clone the EIE source code, using the URL from the previous step: `west init -m <your repo URL>`
22. Run `ls`. You should see your cloned repository.
23. Move into the cloned repository: `cd <your repo name>`
24. Fetch Zephyr and its modules: `west update`
25. Create the files CMake needs to find Zephyr: `west zephyr-export`
26. Install the Python packages west needs: `west packages pip --install`
27. Install the ARM toolchain: `west sdk install --toolchains arm-zephyr-eabi`
28. Continue to [Building and Flashing the Board](#building-and-flashing-the-board).

</details>

## Linux

<details>

<summary>Linux Install Instructions...</summary>

> **Note:** These steps assume Ubuntu 22.04, but you should be able to adapt them to any Linux distribution.

1. Install the dependencies:

   ```bash
   sudo apt install --no-install-recommends git cmake ninja-build gperf ccache dfu-util device-tree-compiler wget python3-dev python3-venv python3-tk xz-utils file make gcc gcc-multilib g++-multilib libsdl2-dev libmagic1
   ```

2. Download the latest [J-Link installer](https://www.segger.com/downloads/jlink/) and run through the setup process.
3. Download [nRF Util](https://www.nordicsemi.com/Products/Development-tools/nRF-Util).
4. Change to your Downloads folder: `cd ~/Downloads`
5. Make nrfutil executable: `chmod +x nrfutil`
6. Make sure `~/.local/bin` exists and is on your `PATH`, then restart your computer. Skip this step if you've done it before.

   ```bash
   mkdir -p ~/.local/bin
   echo 'export PATH="$PATH:$HOME/.local/bin"' >> ~/.profile
   ```

7. Move nrfutil into it: `mv ~/Downloads/nrfutil ~/.local/bin/`
8. Install the nRF device tools: `nrfutil install device`
9. Change to your home directory: `cd ~`
10. Create a directory for your Zephyr projects: `mkdir zephyr-projects`
11. Move into it: `cd zephyr-projects`
12. Create a Python virtual environment: `python3 -m venv .venv`
13. Activate the virtual environment: `source .venv/bin/activate`
14. Install west: `pip install west`
15. Go to the repository you forked during [GitHub Setup](#github-setup), click the green **Code** button, and copy the **HTTPS** URL. Depending on what you named the repository, it should look something like `https://github.com/<your account>/eie_nrf52840.git`. **DO NOT DOWNLOAD THE CODE AS A ZIP.**
16. Clone the EIE source code, using the URL from the previous step: `west init -m <your repo URL>`
17. Run `ls`. You should see your cloned repository.
18. Move into the cloned repository: `cd <your repo name>`
19. Fetch Zephyr and its modules: `west update`
20. Create the files CMake needs to find Zephyr: `west zephyr-export`
21. Install the Python packages west needs: `west packages pip --install`
22. Install the ARM toolchain: `west sdk install --toolchains arm-zephyr-eabi`
23. Continue to [Building and Flashing the Board](#building-and-flashing-the-board).

</details>

## Building and Flashing the Board

1. If you don't already have a terminal open, open one and navigate to the EIE project directory you cloned.
2. Activate the virtual environment if it isn't already active (see the instructions for your OS above).
3. Build the application: `west build -b nrf52840dk/nrf52840 app`
   - Once your application uses the Adafruit 2.8" TFT touch shield (from [module 11](../11_Zephyr_Modules/zephyr_modules.adoc) onwards), you must also tell Zephyr about the shield, or the build fails with an error like `'__device_dts_ord_DT_CHOSEN_zephyr_display_ORD' undeclared`:

     ```bash
     west build -b nrf52840dk/nrf52840 --shield=adafruit_2_8_tft_touch_v2 app
     ```

   - If you change the board or shield, add `-p always` to the command to do a clean (pristine) build.
4. Flash the board: `west flash`

## Troubleshooting

### Windows: Tools Installed but Not Found

#### Symptoms

Any of the following, even though the winget install in step 3 succeeded:

- `west zephyr-export` says CMake is not installed or can't be found.
- `west sdk install` fails with:

  ```text
  Zephyr SDK setup requires 'wget' to be installed and available in the PATH.
  Please install 'wget' and run this script again.
  FATAL ERROR: command "C:\Users\<you>\zephyr-sdk-<version>\setup.cmd /c" failed
  ```

- `west build` complains that it can't find `ninja`, `dtc`, or `gperf`.
- Running one of the tools directly prints `... is not recognized as the name of a cmdlet, function, script file, or operable program` (PowerShell) or `command not found` (Git Bash).

#### Why this happens

When you type a command like `cmake`, Windows only looks for it in the folders listed in your `PATH` environment variable. Installing a program does **not** always add its folder to `PATH`:

- **CMake** (`Kitware.CMake`): the CMake installer only adds itself to `PATH` if you choose that option in its setup wizard. winget runs the installer silently with the default options, so CMake ends up in `C:\Program Files\CMake\bin` without being added to `PATH`.
- **Ninja, gperf, dtc, and wget**: these are "portable" winget packages. winget extracts them into `%LOCALAPPDATA%\Microsoft\WinGet\Packages\<package>` and is supposed to put a shortcut to each one in `%LOCALAPPDATA%\Microsoft\WinGet\Links`, which *is* on your `PATH`. On some machines those shortcuts are never created, so the tools sit in their package folders where nothing can find them. Turning on Windows **Developer Mode** may prevent this, but don't rely on it.
- **7-Zip**: like CMake, it isn't always added to `PATH`.

Running the winget install again, even as administrator, generally does **not** fix this. winget sees the packages as already installed, and an admin install doesn't add the folders either. The fix is to add the folders to `PATH` yourself.

#### Step 1: Find out which tools are affected

Open a **new** PowerShell tab in Windows Terminal and run:

```powershell
foreach ($tool in 'cmake','ninja','gperf','dtc','wget','7z','python','git','nrfutil') {
    $cmd = Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { "{0,-8} OK       {1}" -f $tool, $cmd.Source } else { "{0,-8} MISSING" -f $tool }
}
```

Any tool marked `MISSING` needs fixing. The check uses `-CommandType Application` so that PowerShell's built-in `wget` alias doesn't hide a missing `wget.exe`. To confirm that a missing tool really was installed, and not just left off `PATH`, run `winget list --id <package id>`, for example `winget list --id JernejSimoncic.Wget`. If winget lists the package, it's installed and only `PATH` is wrong. If it doesn't, install it with `winget install <package id>`.

#### Step 2: Add the missing folders to your PATH

Run the following in a PowerShell tab. It does **not** need administrator rights. It:

1. Finds the folders that actually contain `cmake.exe`, `ninja.exe`, `gperf.exe`, `dtc.exe`, `wget.exe`, and `7z.exe`.
2. Adds any of those folders that aren't already there to your **user** `PATH`.

Running it more than once is safe; it never adds the same folder twice.

```powershell
$searchRoots = @(
    "$env:LOCALAPPDATA\Microsoft\WinGet\Packages",
    "C:\Program Files\CMake\bin",
    "C:\Program Files\7-Zip"
) | Where-Object { Test-Path $_ }

$toolDirs = Get-ChildItem $searchRoots -Recurse -ErrorAction SilentlyContinue `
        -Include cmake.exe, ninja.exe, gperf.exe, dtc.exe, wget.exe, 7z.exe |
    ForEach-Object DirectoryName | Sort-Object -Unique

$userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
$current  = $userPath -split ';' | Where-Object { $_ }
$toAdd    = $toolDirs | Where-Object { $current -notcontains $_ }

if ($toAdd) {
    [Environment]::SetEnvironmentVariable('Path', (($current + $toAdd) -join ';'), 'User')
    "Added to user PATH:"; $toAdd
} else {
    "Nothing to add: every tool folder is already on your user PATH."
}
```

If you'd rather do it by hand, open the Start menu, search for **Edit environment variables for your account**, select **Path** under *User variables*, click **Edit**, and add a **New** entry for each folder that contains a missing tool. For reference, the folders are usually:

| Tool  | Folder |
| ----- | ------ |
| CMake | `C:\Program Files\CMake\bin` |
| 7-Zip | `C:\Program Files\7-Zip` |
| Ninja | `%LOCALAPPDATA%\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe` |
| gperf | `%LOCALAPPDATA%\Microsoft\WinGet\Packages\oss-winget.gperf_Microsoft.Winget.Source_8wekyb3d8bbwe` |
| dtc   | `%LOCALAPPDATA%\Microsoft\WinGet\Packages\oss-winget.dtc_Microsoft.Winget.Source_8wekyb3d8bbwe\usr\bin` |
| wget  | `%LOCALAPPDATA%\Microsoft\WinGet\Packages\JernejSimoncic.Wget_Microsoft.Winget.Source_8wekyb3d8bbwe` |

Note that the dtc executable is in a `usr\bin` subfolder, not in the package folder itself.

#### Step 3: Restart your terminal and verify

1. **Close Windows Terminal completely** (every tab and window) and open it again. Tabs that were already open, including Git Bash tabs, keep the old `PATH` until they're restarted. The same goes for VS Code and its built-in terminal.
2. Run the check from [Step 1](#step-1-find-out-which-tools-are-affected) again. Every tool should now be `OK`.
3. In Git Bash, you can also check with `which cmake ninja gperf dtc wget`.

#### Step 4: Resume the setup

Go back to your project directory in Git Bash, reactivate the virtual environment (`source .venv/Scripts/activate` from the `zephyr-projects` folder), and re-run the step that failed.

If `west sdk install` failed partway through, it may have already extracted the SDK to `C:\Users\<you>\zephyr-sdk-<version>`. If re-running it complains that this folder already exists, delete the folder and run `west sdk install --toolchains arm-zephyr-eabi` again.

### `west sdk install` Fails in `listsdk.cmake`

#### Symptoms

`west sdk install --toolchains arm-zephyr-eabi` stops right after `Fetching Zephyr SDK list...` with an error like:

```text
FATAL ERROR: Command '['C:\\Program Files\\CMake\\bin\\cmake.EXE', '-P', '...\\zephyr\\scripts\\west_commands\\sdk\\listsdk.cmake']' returned non-zero exit status 1.
```

The real cause is hidden. If you run that CMake script yourself with `ZEPHYR_BASE` set (west sets it for you), you see the underlying error:

```text
CMake Error at zephyr/cmake/modules/FindZephyr-sdk.cmake:57 (if):
  if given arguments:

    "(" "zephyr" "STREQUAL" ")" "OR" "(" "NOT" "DEFINED" "ZEPHYR_TOOLCHAIN_VARIANT" ")" ...

  Unknown arguments specified
```

#### Why this happens

Zephyr's `cmake/modules/FindZephyr-sdk.cmake` checks the `ZEPHYR_TOOLCHAIN_VARIANT` variable with an unquoted `${ZEPHYR_TOOLCHAIN_VARIANT}`. When that variable isn't set, the expression collapses to `"zephyr" STREQUAL )`, and CMake rejects it as invalid. This has been seen with CMake 4.x on Windows, and Zephyr 4.2 and 4.3 both contain this line, but it could affect any OS with a recent CMake.

#### Fix

Set `ZEPHYR_TOOLCHAIN_VARIANT` to `zephyr`. That's already the default toolchain, so this changes nothing else; it just makes the variable defined.

- **Windows (permanent):** run this in PowerShell, then close and reopen Windows Terminal:

  ```powershell
  [Environment]::SetEnvironmentVariable('ZEPHYR_TOOLCHAIN_VARIANT', 'zephyr', 'User')
  ```

- **macOS:** `echo 'export ZEPHYR_TOOLCHAIN_VARIANT=zephyr' >> ~/.zprofile && source ~/.zprofile`
- **Linux:** `echo 'export ZEPHYR_TOOLCHAIN_VARIANT=zephyr' >> ~/.profile && source ~/.profile`
- **Current terminal only (any OS, Git Bash included):** `export ZEPHYR_TOOLCHAIN_VARIANT=zephyr`

Then re-run `west sdk install --toolchains arm-zephyr-eabi`.

### Build Fails Because the Workspace Path Contains Spaces

#### Symptoms

`west build` stops during the devicetree step with errors where your path has been chopped into pieces at each space, for example:

```text
-- Found devicetree overlay: C:/Users/Carl
-- Found devicetree overlay: Elgario/Desktop/Personal
-- Found devicetree overlay: Projects/zephyr-projects/<your repo>/app/boards/nrf52840dk_nrf52840.overlay
<command-line>: fatal error: C:/Users/Carl: No such file or directory
compilation terminated.
CMake Error at .../zephyr/cmake/modules/extensions.cmake:... (message):
  failed to preprocess devicetree files (error code 1): ...
```

You might also see CMake errors about target names like `..__..__Users__Jane Doe__...__drivers__LED` being "reserved or not valid".

#### Why this happens

Zephyr's build system treats whitespace as the separator between items in many of its lists, including the list of devicetree overlay files. A path with a space in it is read as two or more separate (and nonexistent) paths. This is a limitation of Zephyr itself, not of your code or setup, and there is no setting that turns it off.

Workarounds such as a directory junction (`mklink /J`), symlink, or `subst` drive letter that point at the original folder **do not work** reliably. Zephyr resolves your repository's own modules (such as the `drivers/` folder) back to their real path, which still contains the spaces.

#### Fix: move the workspace to a path without spaces

The whole `zephyr-projects` workspace has to live somewhere with no spaces in the path, such as `C:\zephyr-projects`.

1. **Close anything using the workspace:** terminal tabs whose current folder is inside it, VS Code, and so on. Windows won't move a folder that a program has open.
2. **Move or copy the folder.** In PowerShell:

   ```powershell
   Move-Item "<old path>\zephyr-projects" C:\zephyr-projects
   ```

   If `Move-Item` reports that the folder is in use, close more programs and try again. Or copy it instead with `robocopy "<old path>\zephyr-projects" C:\zephyr-projects /E /XD "<old path>\zephyr-projects\.venv"` and delete the old folder once everything works.
3. **Recreate the virtual environment.** A Python venv stores its own absolute path, so it breaks when moved. In Git Bash:

   ```bash
   cd /c/zephyr-projects
   rm -rf .venv
   python -m venv .venv
   source .venv/Scripts/activate
   pip install west
   ```

4. **Re-register the workspace with west and CMake.** From inside your repository folder:

   ```bash
   cd <your repo name>
   west packages pip --install
   west zephyr-export
   ```

   `west zephyr-export` must be re-run because CMake's package registry still points at the old location.
5. **Do a clean build** so that nothing from the old build folder is reused:

   ```bash
   west build -p always -b nrf52840dk/nrf52840 app
   ```

You do **not** need to re-run `west update` or reinstall the Zephyr SDK. The `.west` folder stores its paths relative to the workspace, and the SDK can stay where it was installed.

### General Tips

- **After installing anything, open a new terminal.** Environment changes (including `PATH`) only apply to programs started afterwards.
- **Make sure the virtual environment is active** before running `west` commands. Your prompt should start with `(.venv)`. If it doesn't, activate it again from your `zephyr-projects` folder.
- **Check the full error message.** `west` often prints a short `FATAL ERROR` line that hides the real problem. Scroll up for the first error in the output, which is usually the most useful one.
