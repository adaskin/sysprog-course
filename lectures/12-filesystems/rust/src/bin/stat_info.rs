// stat_info.rs - lstat() in Rust: std::fs::symlink_metadata
// usage: cargo run --bin stat_info -- <path>...
use std::os::unix::fs::{FileTypeExt, MetadataExt};

fn main() {
    for path in std::env::args().skip(1) {
        // symlink_metadata = lstat, metadata = stat (follows links)
        let m = match std::fs::symlink_metadata(&path) {
            Ok(m) => m,
            Err(e) => { eprintln!("{path}: {e}"); continue; } // errno -> io::Error
        };
        let t = m.file_type();
        let kind = if t.is_file() { "regular file" }
            else if t.is_dir() { "directory" }
            else if t.is_symlink() { "symbolic link" }
            else if t.is_char_device() { "character device" }
            else if t.is_fifo() { "FIFO" }
            else { "other" };
        println!("{path}");
        println!("  type  : {kind}");
        println!("  inode : {}", m.ino());        // st_ino   (MetadataExt: Unix only)
        println!("  links : {}", m.nlink());      // st_nlink
        println!("  mode  : {:04o}", m.mode() & 0o7777);
        println!("  size  : {} bytes", m.len());  // st_size
    }
}
