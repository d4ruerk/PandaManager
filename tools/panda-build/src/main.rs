// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

const APP_ID: &str = "org.cachyos.PandaManager";
const RUNTIME_VER: &str = "6.10";

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    let cmd = args.first().map(String::as_str).unwrap_or("help");

    let source_root = locate_source_root();

    let res = match cmd {
        "build" => cmd_build(&source_root),
        "test" => cmd_test(&source_root),
        "flatpak" => {
            let out = args
                .get(1)
                .map(PathBuf::from)
                .unwrap_or_else(|| source_root.join("PandaManager-1.0.0.flatpak"));
            cmd_flatpak(&source_root, &out)
        }
        "zip" => {
            let out = args
                .get(1)
                .map(PathBuf::from)
                .unwrap_or_else(|| source_root.parent().unwrap_or(&source_root).join("PandaManager 1.0.0.zip"));
            cmd_zip(&source_root, &out)
        }
        _ => {
            print_usage();
            Ok(())
        }
    };

    match res {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("[panda-build] error: {e}");
            ExitCode::FAILURE
        }
    }
}

fn print_usage() {
    println!("panda-build 1.0.0 — PandaManager cross-platform build & packaging tool (GPL-3.0-or-later)");
    println!("Usage:");
    println!("  panda-build build                  Configure & build Release via CMake");
    println!("  panda-build test                   Run CTest suite");
    println!("  panda-build flatpak [out.flatpak]  Build & package .flatpak inside org.kde.Sdk//{RUNTIME_VER}");
    println!("  panda-build zip [out.zip]          Package clean source into .zip archive");
}

fn locate_source_root() -> PathBuf {
    let cwd = env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
    if cwd.join("CMakeLists.txt").exists() {
        return cwd;
    }
    if cwd.join("source").join("CMakeLists.txt").exists() {
        return cwd.join("source");
    }
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .and_then(Path::parent)
        .map(Path::to_path_buf)
        .unwrap_or(cwd)
}

fn run_cmd(mut cmd: Command) -> Result<(), String> {
    let status = cmd
        .status()
        .map_err(|e| format!("failed to execute {:?}: {e}", cmd.get_program()))?;
    if status.success() {
        Ok(())
    } else {
        Err(format!(
            "command {:?} exited with status {}",
            cmd.get_program(),
            status
        ))
    }
}

fn has_tool(name: &str) -> bool {
    Command::new("which")
        .arg(name)
        .output()
        .map(|o| o.status.success())
        .unwrap_or(false)
}

fn cmd_build(source_root: &Path) -> Result<(), String> {
    let build_dir = source_root.join("build");
    let mut cfg = Command::new("cmake");
    cfg.arg("-B")
        .arg(&build_dir)
        .arg("-S")
        .arg(source_root)
        .arg("-DCMAKE_BUILD_TYPE=Release");

    if has_tool("ninja") {
        cfg.arg("-G").arg("Ninja");
    }
    run_cmd(cfg)?;

    let mut bld = Command::new("cmake");
    bld.arg("--build").arg(&build_dir).arg("--parallel");
    run_cmd(bld)
}

fn cmd_test(source_root: &Path) -> Result<(), String> {
    let build_dir = source_root.join("build");
    if !build_dir.exists() {
        cmd_build(source_root)?;
    }
    let mut ctest = Command::new("ctest");
    ctest.arg("--test-dir").arg(&build_dir).arg("--output-on-failure");
    if cfg!(target_os = "linux") && env::var_os("QT_QPA_PLATFORM").is_none() {
        ctest.env("QT_QPA_PLATFORM", "offscreen");
    }
    run_cmd(ctest)
}

fn flatpak_sdk_installed() -> bool {
    Command::new("flatpak")
        .args(["info", &format!("org.kde.Sdk//{RUNTIME_VER}")])
        .output()
        .map(|o| o.status.success())
        .unwrap_or(false)
}

fn cmd_flatpak(source_root: &Path, out_bundle: &Path) -> Result<(), String> {
    if !cfg!(target_os = "linux") {
        return Err("Flatpak packaging is only supported on Linux".to_string());
    }
    if !has_tool("flatpak-builder") {
        return Err(
            "flatpak-builder is required to build a runtime-compatible .flatpak bundle. Install it with your package manager."
                .to_string(),
        );
    }
    if !flatpak_sdk_installed() {
        return Err(format!(
            "org.kde.Sdk//{RUNTIME_VER} is not installed. Run:\n  flatpak install flathub org.kde.Platform//{RUNTIME_VER} org.kde.Sdk//{RUNTIME_VER}"
        ));
    }

    let manifest = source_root.join("flatpak").join(format!("{APP_ID}.yaml"));
    if !manifest.exists() {
        return Err(format!("missing Flatpak manifest at {}", manifest.display()));
    }

    let work_dir = source_root.join("build").join("flatpak-stage");
    let repo_dir = source_root.join("build").join("flatpak-repo");

    if work_dir.exists() {
        fs::remove_dir_all(&work_dir).map_err(|e| e.to_string())?;
    }
    if repo_dir.exists() {
        fs::remove_dir_all(&repo_dir).map_err(|e| e.to_string())?;
    }

    let mut fb = Command::new("flatpak-builder");
    let user_sdk = Command::new("flatpak")
        .args(["info", "--user", &format!("org.kde.Sdk//{RUNTIME_VER}")])
        .output()
        .map(|o| o.status.success())
        .unwrap_or(false);
    if user_sdk {
        fb.arg("--user");
    }
    fb.arg("--force-clean")
        .arg("--disable-rofiles-fuse")
        .arg("--repo")
        .arg(&repo_dir)
        .arg(&work_dir)
        .arg(&manifest);
    run_cmd(fb)?;

    if let Some(parent) = out_bundle.parent() {
        fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    let mut bundle = Command::new("flatpak");
    bundle.args([
        "build-bundle",
        repo_dir.to_str().ok_or("invalid repo_dir")?,
        out_bundle.to_str().ok_or("invalid output path")?,
        APP_ID,
    ]);
    run_cmd(bundle)?;

    let _ = fs::remove_dir_all(&work_dir);
    let _ = fs::remove_dir_all(&repo_dir);
    println!("[panda-build] created Flatpak bundle: {}", out_bundle.display());
    Ok(())
}

fn cmd_zip(source_root: &Path, out_zip: &Path) -> Result<(), String> {
    let parent = source_root.parent().unwrap_or(source_root);
    let folder_name = source_root
        .file_name()
        .and_then(|n| n.to_str())
        .ok_or("invalid source directory name")?;

    if out_zip.exists() {
        fs::remove_file(out_zip).map_err(|e| e.to_string())?;
    }

    let mut zip = Command::new("zip");
    zip.current_dir(parent)
        .arg("-r")
        .arg("-9")
        .arg(out_zip)
        .arg(folder_name)
        .arg("-x")
        .arg(format!("{folder_name}/build/*"))
        .arg(format!("{folder_name}/tools/panda-build/target/*"));
    run_cmd(zip)?;
    println!("[panda-build] created zip archive: {}", out_zip.display());
    Ok(())
}
