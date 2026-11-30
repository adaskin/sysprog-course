// tokio_shutdown.rs: epoll echo server + graceful Ctrl-C, the async way.
// tokio turns signals into events of the same event loop (self-pipe inside),
// the Rust version of signalfd_epoll.c.   cargo run --bin tokio_shutdown
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::TcpListener;
use tokio::signal::unix::{signal, SignalKind};

#[tokio::main]
async fn main() -> std::io::Result<()> {
    let listener = TcpListener::bind("127.0.0.1:8080").await?;
    let mut term = signal(SignalKind::terminate())?;      // SIGTERM as a stream
    loop {
        tokio::select! {                                   // wait for ANY event
            res = listener.accept() => {
                let (mut sock, _) = res?;
                tokio::spawn(async move {
                    let mut buf = [0u8; 512];
                    while let Ok(n) = sock.read(&mut buf).await {
                        if n == 0 || sock.write_all(&buf[..n]).await.is_err() { break; }
                    }
                });
            }
            _ = tokio::signal::ctrl_c() => { println!("SIGINT: shutting down"); break; }
            _ = term.recv()             => { println!("SIGTERM: shutting down"); break; }
        }
    }
    Ok(())
}
