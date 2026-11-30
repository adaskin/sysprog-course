// flag.rs: the "volatile sig_atomic_t flag" pattern in Rust.
// cargo run --bin flag     (then press Ctrl-C)
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::{thread, time::Duration};

fn main() -> std::io::Result<()> {
    let stop = Arc::new(AtomicBool::new(false));
    // the "handler" only sets the flag (signal-hook installs it with sigaction)
    signal_hook::flag::register(signal_hook::consts::SIGINT, Arc::clone(&stop))?;
    signal_hook::flag::register(signal_hook::consts::SIGTERM, Arc::clone(&stop))?;

    println!("PID {}: press Ctrl-C", std::process::id());
    while !stop.load(Ordering::Relaxed) {
        thread::sleep(Duration::from_millis(200)); // "work"
    }
    println!("cleanup, bye!");
    Ok(())
}
