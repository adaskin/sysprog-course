// list_dir.rs - opendir/readdir/closedir in Rust
// usage: cargo run --bin list_dir -- [dir]
use std::os::unix::fs::DirEntryExt;

fn main() -> std::io::Result<()> {
    let dir = std::env::args().nth(1).unwrap_or(".".into());
    for entry in std::fs::read_dir(&dir)? {   // opendir; "." and ".." are skipped
        let entry = entry?;                   // readdir can fail too
        let m = entry.metadata()?;            // fstatat(dirfd, name, NOFOLLOW)
        let kind = if m.is_dir() { 'd' } else if m.is_symlink() { 'l' } else { '-' };
        println!("{kind} {:>8} {:>10}  {}", entry.ino(), m.len(),
                 entry.file_name().to_string_lossy());
    }
    Ok(())                                    // closedir happens on drop
}
