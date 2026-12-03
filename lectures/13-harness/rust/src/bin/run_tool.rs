// run_tool.rs: run_tool.c in Rust.
//   cargo run --bin run_tool -- sleep 100
//   cargo run --bin run_tool -- sh -c "sleep 100 & echo started"
//   cargo run --bin run_tool -- yes
use nix::sys::resource::{setrlimit, Resource};
use nix::sys::signal::{killpg, Signal};
use nix::unistd::Pid;
use std::io::Read;
use std::os::unix::process::{CommandExt, ExitStatusExt};
use std::process::{Command, Stdio};
use std::sync::mpsc;
use std::thread;
use std::time::{Duration, Instant};

const TIMEOUT: Duration = Duration::from_secs(2);
const MAX_OUTPUT: usize = 512;      // bytes kept for the model
const KILL_AFTER: usize = 1 << 20;  // bytes after which we give up

fn main() -> std::io::Result<()> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if args.is_empty() {
        eprintln!("usage: run_tool <prog> [args...]");
        std::process::exit(2);
    }

    // One pipe for stdout AND stderr (std::io::pipe, Rust >= 1.87).
    let (mut reader, writer) = std::io::pipe()?;
    let mut cmd = Command::new(&args[0]);       // no shell: argv goes to exec
    cmd.args(&args[1..])
        .stdin(Stdio::null())
        .stdout(writer.try_clone()?)
        .stderr(writer)
        .process_group(0);                      // setpgid(0, 0)
    unsafe {
        // pre_exec = code that runs in the child between fork and exec.
        // unsafe: only async-signal-safe things are allowed here.
        cmd.pre_exec(|| {
            setrlimit(Resource::RLIMIT_CPU, 1, 2)?;
            #[cfg(not(target_os = "macos"))] // 🍎 macOS does not enforce RLIMIT_AS
            setrlimit(Resource::RLIMIT_AS, 256 << 20, 256 << 20)?;
            Ok(())
        });
    }
    let start = Instant::now();
    let mut child = cmd.spawn()?;
    drop(cmd);   // !!! `cmd` still holds our copies of the write end: no EOF until dropped
    let pgid = Pid::from_raw(child.id() as i32);

    // A reader thread drains the pipe; the main thread watches the clock.
    let (tx, rx) = mpsc::channel();
    thread::spawn(move || {
        let (mut kept, mut total, mut buf) = (Vec::new(), 0usize, [0u8; 4096]);
        while let Ok(n) = reader.read(&mut buf) {
            if n == 0 { break; }                         // EOF
            total += n;
            let room = MAX_OUTPUT.saturating_sub(kept.len());
            kept.extend_from_slice(&buf[..n.min(room)]);
            if total > KILL_AFTER { break; }
        }
        let _ = tx.send((kept, total));
    });

    let mut why = "";
    let (kept, total) = loop {
        if let Ok(done) = rx.recv_timeout(Duration::from_millis(10)) {
            if done.1 > KILL_AFTER { why = " (output flood)"; }
            break done;
        }
        if start.elapsed() >= TIMEOUT {
            why = " (timeout)";
            let _ = killpg(pgid, Signal::SIGKILL);     // kill(-pgid, SIGKILL)
            break rx.recv().unwrap();                 // group dead -> EOF arrives
        }
    };
    let _ = killpg(pgid, Signal::SIGKILL);            // flood, or background stragglers
    let status = child.wait()?;                       // waitpid: no zombies
    // (a real harness also needs a deadline here: see the waitpid loop in run_tool.c)

    let how = match (status.code(), status.signal()) {
        (Some(c), _) => format!("exit {c}"),
        (_, Some(s)) => format!("killed by {}", Signal::try_from(s).map(|s| s.as_str()).unwrap_or("?")),
        _ => "unknown".into(),
    };
    println!("⚙️  {how}{why}, {} ms, {total} bytes (kept {})",
             start.elapsed().as_millis(), kept.len());
    println!("👀 {}", String::from_utf8_lossy(&kept[..kept.len().min(120)]));
    Ok(())
}
