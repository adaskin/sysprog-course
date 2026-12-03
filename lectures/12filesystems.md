# 🗄️ File-System System Calls (brief notes)

📂 All code for this lecture is in [`12-filesystems/`](12-filesystems/) (`make` builds the C examples; the 🦀 Rust examples are in [`12-filesystems/rust/`](12-filesystems/rust/), run them with `cargo run --bin <name>`).

---

## 🗺️ Where We Are

You already know the calls that move **bytes** (Week 3):

```c
int fd = open("data.bin", O_RDONLY);   /* name -> fd */
read(fd, buf, n);  write(fd, buf, n);  lseek(fd, 0, SEEK_SET);
close(fd);
```

Today: the calls that work on the **file system around the bytes**:

- 🔍 *what is this file?* → `stat`, `fstat`, `lstat`
- 📂 *what is in this directory?* → `opendir`, `readdir`, `closedir`
- 🔗 *what is a name?* → `link`, `symlink`, `unlink`, `rename`
- 💾 *is it really on disk?* → `fsync`, and the **temp + rename** pattern

---

## 🧱 Three Layers: Name → Inode → Data

![Names, inodes and data blocks](images/w12-inode-links.svg)

- 📁 A **directory** is a table of `(name → inode number)` entries. The name lives *only* here.
- 🗂️ An **inode** holds everything else: type, size, owner, permissions, times, link count, where the data blocks are.
- 💾 **Data blocks** hold the bytes that `read()` returns.

```bash
ls -i          # show inode numbers
stat file.txt  # show the whole inode   (🍎 macOS: stat -x file.txt)
```

---

## 🔍 Reading the Inode: `stat()`

```c
#include <sys/stat.h>
int stat (const char *path, struct stat *st);  /* follows symlinks   */
int lstat(const char *path, struct stat *st);  /* the link itself    */
int fstat(int fd,           struct stat *st);  /* an already-open fd */
```

| Field | Meaning |
|---|---|
| `st_mode` | file type + permission bits (test with `S_ISREG`, `S_ISDIR`, `S_ISLNK`, ...) |
| `st_ino` | inode number |
| `st_nlink` | how many names point to this inode |
| `st_uid`, `st_gid` | owner |
| `st_size` | size in bytes |
| `st_mtime` | last modification time |

```c
struct stat st;
if (lstat(argv[i], &st) == -1) { perror(argv[i]); continue; }
if (S_ISDIR(st.st_mode)) puts("directory");
printf("inode=%lu links=%lu size=%lld\n", (unsigned long)st.st_ino,
       (unsigned long)st.st_nlink, (long long)st.st_size);
```

▶️ `./stat_info file.txt /dev/null . some_symlink` ([`stat_info.c`](12-filesystems/stat_info.c))

💡 `fstat(fd, ...)` is how you get a file's size before you `read()` or `mmap()` it.

---

# 🦀 Rust Callout: `stat` in Rust

```rust
// rust/src/bin/stat_info.rs
use std::os::unix::fs::MetadataExt;

let m = std::fs::symlink_metadata(&path)?;  // lstat   (fs::metadata = stat)
println!("dir? {}", m.is_dir());            // S_ISDIR(st_mode)
println!("inode={} links={} size={}", m.ino(), m.nlink(), m.len());
```

- `MetadataExt` gives the Unix-only fields (`ino`, `nlink`, `mode`, `uid`).
- 🌐 JavaScript (Node.js): `fs.lstatSync(path)` returns `{ ino, nlink, size, mode, ... }`.

*(🦀 boxes are pattern-recognition only. You don't need to write Rust.)*

---

## 📂 Reading a Directory

```c
#include <dirent.h>
DIR *d = opendir(path);
struct dirent *e;
while ((e = readdir(d)) != NULL) {        /* NULL = end (or error) */
    printf("%lu %s\n", (unsigned long)e->d_ino, e->d_name);
}
closedir(d);
```

- Every directory contains `.` (itself) and `..` (its parent): skip them when you recurse.
- The order is **not** sorted. `ls` sorts for you.
- 🍎 macOS/BSD: `struct dirent` also has `d_namlen`; Linux does **not**. Use `strlen(e->d_name)` for code that builds on both.
- `d_type` (`DT_DIR`, `DT_REG`, ...) exists on Linux and macOS but is not POSIX, and some file systems return `DT_UNKNOWN`. When in doubt, `stat` it.
- `mkdir(path, 0755)` creates a directory, `rmdir(path)` removes an **empty** one.

---

## ⚠️ Classic Bug: `d_name` Is Not a Path

```c
stat(e->d_name, &st);   /* ❌ looks for the name in YOUR cwd, not in `path` */
```

This works only when `path` is `"."`. (The older [`dir_search.c`](12-filesystems/dir_search.c) and [`directory_search.c`](12-filesystems/directory_search.c) had this bug; both are fixed now, one with each method.) Two fixes:

```c
/* ✅ 1: build the full path */
snprintf(full, sizeof full, "%s/%s", path, e->d_name);
lstat(full, &st);

/* ✅ 2: resolve the name relative to the open directory */
fstatat(dirfd(d), e->d_name, &st, AT_SYMLINK_NOFOLLOW);
```

▶️ `./list_dir /etc` ([`list_dir.c`](12-filesystems/list_dir.c)) prints a tiny `ls -l`.

---

# 🦀 Rust Callout: `read_dir`

```rust
// rust/src/bin/list_dir.rs
for entry in std::fs::read_dir(&dir)? {   // opendir (skips . and ..)
    let entry = entry?;                   // readdir can fail too
    let m = entry.metadata()?;            // fstatat(dirfd, name, NOFOLLOW)
    println!("{} {}", m.len(), entry.file_name().to_string_lossy());
}                                         // closedir on drop
```

- The `d_name` bug cannot happen: `entry.path()` is already the full path.
- 🌐 JavaScript (Node.js): `fs.readdirSync(dir, { withFileTypes: true })`.

---

## 🔗 Names Are Links

| Call | Shell | What it does |
|---|---|---|
| `link(old, new)` | `ln old new` | adds a **2nd name** for the same inode (`st_nlink++`) |
| `symlink(target, name)` | `ln -s target name` | makes a **new inode** that stores the *text* `target` |
| `readlink(name, buf, n)` | `readlink name` | reads that text (no `'\0'` added!) |
| `unlink(name)` | `rm name` | removes **one name** (`st_nlink--`) |
| `rename(old, new)` | `mv old new` | moves a name; replaces `new` **atomically** |

▶️ `./links_demo` ([`links_demo.c`](12-filesystems/links_demo.c)):

```text
after link + symlink:
  a          inode=589829 links=2 size=6
  b          inode=589829 links=2 size=6
  s          inode=589830 links=1 size=1  <- symlink
  s -> "a"
after unlink("a"):
  a          (gone)
  b          inode=589829 links=1 size=6
  open("s") -> fails: dangling
```

- 🔗 Hard link: same inode, so the data survives while **any** name is left. It cannot cross file systems or point to a directory.
- 🪧 Symlink: just a path string, so it can point anywhere, even to nothing (**dangling**).

---

## 🗑️ "Deleting" an Open File

There is no `delete()` system call. The kernel frees the inode and its blocks only when:

> **link count == 0** ✅ **and** no process has it open ✅

```c
int fd = open("b", O_WRONLY);
unlink("b");                        /* last name is gone...           */
write(fd, "still writable\n", 15);  /* ...but the inode is still alive */
close(fd);                          /* NOW the space is freed          */
```

💡 Why this matters:

- 🧹 A program can create a temp file and `unlink` it at once: it vanishes automatically when the program exits or crashes.
- 🐘 "I deleted a 10 GB log but the disk is still full!" A running process still has it open (`lsof +L1` shows such files).

---

# 🦀 Rust Callout: links

```rust
// rust/src/bin/links_demo.rs
use std::os::unix::fs::symlink;

std::fs::hard_link("a", "b")?;          // link
symlink("a", "s")?;                     // symlink
let t = std::fs::read_link("s")?;       // readlink -> PathBuf ("a")
std::fs::remove_file("a")?;             // unlink
std::fs::rename("old", "new")?;         // rename
```

- 🌐 JavaScript (Node.js): `fs.linkSync`, `fs.symlinkSync`, `fs.unlinkSync`, `fs.renameSync`.

---

## 🛠️ Changing the Inode

| Call | Shell | Changes |
|---|---|---|
| `chmod(path, 0640)` / `fchmod(fd, ...)` | `chmod 640 f` | permission bits in `st_mode` |
| `chown(path, uid, gid)` | `chown` | owner (usually needs root) |
| `truncate(path, len)` / `ftruncate(fd, len)` | `truncate -s` (Linux only) | `st_size` (grow with zeros or cut) |
| `utimensat(...)` | `touch` | access / modification times |
| `access(path, R_OK)` | `test -r` | *checks* permission, changes nothing |

- 🎭 The `mode` you pass to `open`/`mkdir` is filtered by the **umask**: `0666 & ~022 = 0644`.
- ⏱️ `access()` then `open()` is a race (the file can change in between). Just `open()` and check the error.

---

## 💾 Is It on Disk Yet?

`write()` returning means the kernel **has the data in its page cache**, not that it is on the disk. A power cut can still lose it.

```c
write(fd, buf, n);
fsync(fd);     /* block until data + inode reach the disk */
```

The second problem: a reader (or a crash) can see a **half-written** file while you overwrite it. 😱

### ✅ The temp + `fsync` + `rename` pattern

```c
int fd = open("cache.json.tmp.1234", O_WRONLY | O_CREAT | O_EXCL, 0644);
write_all(fd, data, len);              /* loop: write() may be partial */
fsync(fd);
close(fd);
rename("cache.json.tmp.1234", "cache.json");   /* atomic name swap */
```

- Readers see the **old** file or the **new** file, never half of one.
- Editors, package managers, databases and model-checkpoint savers all use this trick.
- (For full crash safety you can also `fsync` the **directory**, so the new name itself is durable.)
- 🍎 macOS: `fsync` does not force the drive to empty its own cache. Use `fcntl(fd, F_FULLFSYNC)` there ([`atomic_save.c`](12-filesystems/atomic_save.c) does this with `#ifdef F_FULLFSYNC`; Rust's `sync_all` does it for you).

▶️ `./atomic_save cache.txt "model=v2"` ([`atomic_save.c`](12-filesystems/atomic_save.c))

---

# 🦀 Rust Callout: atomic save

```rust
// rust/src/bin/atomic_save.rs
let tmp = format!("{path}.tmp.{}", std::process::id());
let mut f = OpenOptions::new().write(true).create_new(true).open(&tmp)?; // O_CREAT|O_EXCL
f.write_all(data)?;              // the partial-write loop, done for you
f.sync_all()?;                   // fsync
std::fs::rename(&tmp, path)?;    // atomic swap
```

- 🌐 JavaScript (Node.js): `fs.writeFileSync(tmp, data); fs.renameSync(tmp, path);`

---

## 📚 Summary

| Question | C system call | Rust `std` |
|---|---|---|
| What is this file? | `stat` / `lstat` / `fstat` | `fs::metadata` / `symlink_metadata` / `File::metadata` |
| What is in this dir? | `opendir` / `readdir` / `closedir` | `fs::read_dir` |
| Make / remove a dir | `mkdir` / `rmdir` | `fs::create_dir` / `remove_dir` |
| Add a name | `link` / `symlink` | `fs::hard_link` / `os::unix::fs::symlink` |
| Remove a name | `unlink` | `fs::remove_file` |
| Move / replace a name | `rename` | `fs::rename` |
| Flush to disk | `fsync` | `File::sync_all` |

🧠 Remember: **names live in directories, metadata lives in the inode, bytes live in data blocks.**

---

## 🧪 Try It

1. Run `./stat_info` on a file, then `ln` it twice and run it again. Which field changed?
2. Make [`directory_search.c`](12-filesystems/directory_search.c) search **recursively** (skip `.` and `..`, and do not follow symlinks into loops).
3. Run `while true; do cat cache.txt; done` in one terminal and `./atomic_save cache.txt ...` repeatedly in another. Can you ever see a half-written file? Now try with `echo ... > cache.txt` instead.

---

## 📖 References

- `man 2 stat`, `man 3 readdir`, `man 2 link`, `man 2 rename`, `man 2 fsync`
- [The Linux Programming Interface, Michael Kerrisk](https://man7.org/tlpi/index.html): chapters 14 to 18
- [CS 341 Coursebook, UIUC](https://cs341.cs.illinois.edu/coursebook/index.html): the Filesystems chapter
