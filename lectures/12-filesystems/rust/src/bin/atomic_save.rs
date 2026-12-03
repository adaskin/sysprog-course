// atomic_save.rs - temp file + fsync + rename, in Rust
// usage: cargo run --bin atomic_save -- <file> <text>
use std::fs::{self, OpenOptions};
use std::io::Write;

fn atomic_save(path: &str, data: &[u8]) -> std::io::Result<()> {
    let tmp = format!("{path}.tmp.{}", std::process::id());
    let mut f = OpenOptions::new().write(true).create_new(true).open(&tmp)?; // O_CREAT|O_EXCL
    let result = f.write_all(data)            // partial-write loop for us
        .and_then(|_| f.sync_all())           // fsync (F_FULLFSYNC on macOS)
        .and_then(|_| fs::rename(&tmp, path)); // atomic swap of the name
    if result.is_err() {
        let _ = fs::remove_file(&tmp);        // clean up on any error
    }
    result
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("usage: atomic_save <file> <text>");
        std::process::exit(1);
    }
    if let Err(e) = atomic_save(&args[1], args[2].as_bytes()) {
        eprintln!("atomic_save: {e}");
        std::process::exit(1);
    }
    println!("saved {} bytes to {}", args[2].len(), args[1]);
}
