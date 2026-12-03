// links_demo.rs - link / symlink / unlink in Rust
// usage: cargo run --bin links_demo
use std::fs;
use std::io::Write;
use std::os::unix::fs::{symlink, MetadataExt};

fn show(p: &str) {
    match fs::symlink_metadata(p) {
        Ok(m) => println!("  {p:<3} inode={} links={}", m.ino(), m.nlink()),
        Err(_) => println!("  {p:<3} (gone)"),
    }
}

fn main() -> std::io::Result<()> {
    let _ = fs::create_dir("links_tmp");          // mkdir
    std::env::set_current_dir("links_tmp")?;      // chdir
    for p in ["a", "b", "s"] { let _ = fs::remove_file(p); }

    let mut f = fs::File::create("a")?;           // open(O_CREAT|O_TRUNC)
    f.write_all(b"hello\n")?;
    fs::hard_link("a", "b")?;                     // link
    symlink("a", "s")?;                           // symlink
    show("a"); show("b"); show("s");
    println!("  s -> {:?}", fs::read_link("s")?); // readlink

    fs::remove_file("a")?;                        // unlink
    println!("after unlink(a):");
    show("a"); show("b");
    println!("  open(s): {:?}", fs::File::open("s").err().map(|e| e.kind()));

    fs::remove_file("b")?;                        // last name gone...
    f.write_all(b"still writable\n")?;            // ...but f is still open
    println!("after unlink(b): links={}", f.metadata()?.nlink()); // fstat
    drop(f);                                      // close: inode freed now

    fs::remove_file("s")?;
    std::env::set_current_dir("..")?;
    fs::remove_dir("links_tmp")                   // rmdir
}
