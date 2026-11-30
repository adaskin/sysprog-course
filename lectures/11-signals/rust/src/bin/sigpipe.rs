// sigpipe.rs: Rust programs IGNORE SIGPIPE by default (the runtime sets
// SIG_IGN before main), so writing to a closed pipe gives an Err(EPIPE)
// instead of killing the process.   cargo run --bin sigpipe | head -1
use std::io::Write;

fn main() {
    let mut out = std::io::stdout().lock();
    for i in 0.. {
        if let Err(e) = writeln!(out, "line {i}") {
            eprintln!("write failed after {i} lines: {e}");
            break;
        }
    }
}
