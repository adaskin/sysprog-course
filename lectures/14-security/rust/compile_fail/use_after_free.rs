// rustc must REJECT this file: error[E0505]/E0382 (test.sh checks it)
fn main() {
    let name = String::from("alice");
    let r = &name;    // borrow
    drop(name);       // free while borrowed  -> error[E0505]
    println!("{r}");
}
