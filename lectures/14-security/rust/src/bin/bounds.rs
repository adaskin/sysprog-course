// bounds.rs - the C overflow_flag.c bug cannot happen in safe Rust.
// run: cargo run --bin bounds -- AAAAAAAAAAAA
//
// - String grows as needed (like C++ std::string).
// - A fixed buffer [u8; 8] is still checked: copying 12 bytes into it
//   PANICS (a clean stop with a message), it never writes past the end.
// - .get(i) returns Option: no panic, you must handle None.
struct User {
    name: [u8; 8],
    is_admin: bool,
}

fn main() {
    let input = std::env::args().nth(1).unwrap_or_else(|| "alice".into());
    let bytes = input.as_bytes();

    let mut u = User { name: [0; 8], is_admin: false };

    // safe, truncating copy (what snprintf does in C)
    let n = bytes.len().min(u.name.len());
    u.name[..n].copy_from_slice(&bytes[..n]);
    println!("name = {:?}, is_admin = {}", String::from_utf8_lossy(&u.name[..n]), u.is_admin);

    // .get() instead of [] when the index comes from outside
    match u.name.get(10) {
        Some(b) => println!("name[10] = {b}"),
        None => println!("name.get(10) = None (out of bounds, no crash)"),
    }

    // the "strcpy" way: copy everything. Rust checks the length -> panic
    if bytes.len() > u.name.len() {
        println!("now copying {} bytes into [u8; 8] ...", bytes.len());
        u.name[..bytes.len()].copy_from_slice(bytes); // panics here
    }
    println!("is_admin = {}", u.is_admin);
}
