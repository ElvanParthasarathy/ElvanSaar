use std::env;
use std::path::PathBuf;

fn main() {
    let manifest_dir = env::var("CARGO_MANIFEST_DIR").unwrap();
    let root_dir = PathBuf::from(manifest_dir).parent().unwrap().to_path_buf();

    // Link Directories
    let art_lib      = root_dir.join("art-engine").join("build").join("Release");
    let framework_lib= root_dir.join("framework-shim").join("build").join("Release");
    let graphics_lib = root_dir.join("graphics-engine").join("build").join("Release");
    let services_lib = root_dir.join("services-bridge").join("build").join("Release");

    println!("cargo:rustc-link-search=native={}", art_lib.display());
    println!("cargo:rustc-link-search=native={}", framework_lib.display());
    println!("cargo:rustc-link-search=native={}", graphics_lib.display());
    println!("cargo:rustc-link-search=native={}", services_lib.display());

    // Link Libraries
    println!("cargo:rustc-link-lib=static=saar_art");
    println!("cargo:rustc-link-lib=static=saar_framework");
    println!("cargo:rustc-link-lib=static=saar_graphics");
    println!("cargo:rustc-link-lib=static=saar_services");

    // Windows Native Libraries (Syscalls and GDI)
    println!("cargo:rustc-link-lib=user32");
    println!("cargo:rustc-link-lib=gdi32");
    println!("cargo:rustc-link-lib=msimg32");
    println!("cargo:rustc-link-lib=wininet");

    // Rebuild if any lib changes
    println!("cargo:rerun-if-changed=../art-engine/build/Release/saar_art.lib");
}
