// checked_math.rs - the int_overflow.c bug in Rust.
// run: cargo run --bin checked_math
//
// A plain `count * size` PANICS on overflow in debug builds, but WRAPS
// (like C) in --release builds. So for sizes that come from outside, say what you want:
//   checked_mul -> Option, saturating_mul, wrapping_mul, overflowing_mul
fn main() {
    let count: usize = usize::MAX / 4 + 2; // e.g. from a file header
    let size: usize = std::mem::size_of::<u32>();

    match count.checked_mul(size) {
        Some(bytes) => println!("allocate {bytes} bytes"),
        None => println!("checked_mul: overflow detected, refusing"),
    }
    println!("wrapping_mul = {} (what C does)", count.wrapping_mul(size));

    // Vec checks too: with_capacity(count) would panic "capacity overflow";
    // try_reserve returns an error you can handle instead.
    let mut v: Vec<u32> = Vec::new();
    match v.try_reserve(count) {
        Ok(()) => println!("reserved"),
        Err(e) => println!("try_reserve: {e}"),
    }
}
