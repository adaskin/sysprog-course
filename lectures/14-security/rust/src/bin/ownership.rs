// ownership.rs - why use-after-free and dangling references do not compile.
// run: cargo run --bin ownership
// The broken versions are in ../../compile_fail/ ; test.sh checks that
// rustc REJECTS them.
fn longest<'a>(a: &'a str, b: &'a str) -> &'a str {
    if a.len() >= b.len() { a } else { b }
}

fn main() {
    // 1. move = transfer of ownership (like unique_ptr, but checked at compile time)
    let name = String::from("alice");
    let owner = name; // `name` can no longer be used
    // println!("{name}");          // ❌ error[E0382]: borrow of moved value
    println!("owner = {owner}");

    // 2. drop() frees; using it afterwards is a compile error
    let data = vec![1, 2, 3];
    drop(data);
    // println!("{:?}", data);      // ❌ error[E0382]: use after move (free)

    // 3. no iterator invalidation: cannot push while a reference is alive
    let mut v = vec![1, 2, 3];
    let first = v[0]; // copy the value, not a reference
    for i in 0..100 {
        v.push(i);
    }
    println!("first = {first}, len = {}", v.len());

    // 4. lifetimes: the result must not outlive its inputs
    let a = String::from("hello");
    let r;
    {
        let b = String::from("hi");
        r = longest(&a, &b).to_string(); // own a copy, so `b` may die
    }
    println!("longest = {r}");

    // 5. threads: data races are compile errors (Send/Sync, lecture 7)
    let counter = std::sync::Arc::new(std::sync::Mutex::new(0));
    let hs: Vec<_> = (0..4)
        .map(|_| {
            let c = counter.clone();
            std::thread::spawn(move || *c.lock().unwrap() += 1)
        })
        .collect();
    for h in hs {
        h.join().unwrap();
    }
    println!("counter = {}", counter.lock().unwrap());
}
