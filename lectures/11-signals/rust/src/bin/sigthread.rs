// sigthread.rs: a dedicated signal thread (like sigwait). Inside the loop we
// are in NORMAL code, not in a handler, so println! is fine.
// cargo run --bin sigthread    (try: kill -USR1 <pid>, then Ctrl-C)
use signal_hook::consts::{SIGINT, SIGTERM, SIGUSR1};
use signal_hook::iterator::Signals;

fn main() -> std::io::Result<()> {
    let mut signals = Signals::new([SIGINT, SIGTERM, SIGUSR1])?;
    let handle = std::thread::spawn(move || {
        for sig in signals.forever() {          // blocks like sigwait()
            match sig {
                SIGUSR1 => println!("reload config"),
                _ => { println!("got {sig}, stopping"); break; }
            }
        }
    });
    println!("PID {}", std::process::id());
    handle.join().unwrap();
    Ok(())
}
