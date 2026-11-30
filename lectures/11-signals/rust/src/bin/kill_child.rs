// kill_child.rs: fork_sigint.c in Rust. Start a child, send it SIGINT with
// kill(2), then wait and see HOW it ended (WIFSIGNALED / WTERMSIG).
use nix::sys::signal::{kill, Signal};
use nix::unistd::Pid;
use std::os::unix::process::ExitStatusExt;
use std::process::Command;

fn main() -> std::io::Result<()> {
    let mut child = Command::new("sleep").arg("100").spawn()?;   // fork + exec
    let pid = Pid::from_raw(child.id() as i32);
    kill(pid, Signal::SIGINT).expect("kill");                   // kill(pid, SIGINT)
    let status = child.wait()?;                                  // waitpid
    println!("child {pid} exited: code={:?} signal={:?}", status.code(), status.signal());
    Ok(())
}
