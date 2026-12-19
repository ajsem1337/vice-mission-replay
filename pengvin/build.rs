use std::path::{Path, PathBuf};
use std::process::Command;

const UPSTREAM: &str = "../tools/mission-replay";

/// Upstream's sources stay as they are in `../tools`; the build changes a copy.
fn patched(out: &Path) -> PathBuf {
    let dir = out.join("mission-replay");
    let _ = std::fs::remove_dir_all(&dir);
    let run = |command: &mut Command| {
        let status = command
            .status()
            .unwrap_or_else(|e| panic!("{command:?}: {e}"));
        assert!(status.success(), "{command:?} failed");
    };
    run(Command::new("cp").arg("-r").arg(UPSTREAM).arg(&dir));
    run(Command::new("patch")
        .args(["-p1", "-s", "-F0", "-i"])
        .arg(std::fs::canonicalize("port/upstream.patch").unwrap())
        .arg("-d")
        .arg(&dir));
    for header in ["net_read.h", "saves_folder.h"] {
        std::fs::copy(Path::new("port").join(header), dir.join(header)).unwrap();
    }
    dir
}

fn build(root: &Path, std: &str) -> cc::Build {
    let mut b = cc::Build::new();
    b.cpp(true)
        .std(std)
        .opt_level(2)
        .cargo_metadata(false)
        .includes([
            "port",
            "port/win32",
            "sdk/pengvin-mod/include",
            "sdk/vicehook-flow",
        ])
        .flag("-g1")
        .flag("-fno-omit-frame-pointer")
        .flag("-fno-gnu-unique")
        .flag("-fvisibility=hidden")
        .flag("-Wno-format")
        .flag("-Wno-cast-function-type")
        .flag(format!("-ffile-prefix-map={}=.", root.display()));
    b
}

fn main() {
    let root = PathBuf::from(std::env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(std::env::var_os("OUT_DIR").unwrap());
    for dir in [
        UPSTREAM,
        "port",
        "sdk/vicehook-flow",
        "sdk/pengvin-mod/include",
    ] {
        println!("cargo::rerun-if-changed={dir}");
    }
    let upstream = patched(&out);
    let objects = build(&root, "c++17")
        .flag("-Wno-unused-function")
        .file(upstream.join("MissionReplay.cpp"))
        .compile_intermediates();
    build(&root, "c++20")
        .files([
            "port/host.cpp",
            "port/win32.cpp",
            "sdk/vicehook-flow/flow.cpp",
        ])
        .objects(objects)
        .compile("mission_replay_cpp");
    for arg in [
        "-Wl,--whole-archive".to_owned(),
        out.join("libmission_replay_cpp.a").display().to_string(),
        "-Wl,--no-whole-archive".to_owned(),
        "-lstdc++".to_owned(),
        "-Wl,-z,defs".to_owned(),
    ] {
        println!("cargo::rustc-cdylib-link-arg={arg}");
    }
}
