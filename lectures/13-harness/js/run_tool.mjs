// run_tool.mjs: the same idea in Node.js:  node js/run_tool.mjs sleep 100
import { spawn } from "node:child_process";

const [prog, ...args] = process.argv.slice(2);
const child = spawn(prog, args, {        // no shell unless you pass shell: true
  stdio: ["ignore", "pipe", "pipe"],     // stdin = /dev/null
  detached: true,                        // setsid(): its own process group
});
let kept = "", total = 0;
const keep = (chunk) => {
  total += chunk.length;
  if (kept.length < 512) kept += chunk.toString().slice(0, 512 - kept.length);
};
child.stdout.on("data", keep);
child.stderr.on("data", keep);

const timer = setTimeout(() => process.kill(-child.pid, "SIGKILL"), 2000);  // kill(-pgid)
child.on("close", (code, signal) => {    // "close" = exited AND pipes at EOF
  clearTimeout(timer);
  console.log(`exit=${code} signal=${signal} bytes=${total}\n${kept.slice(0, 120)}`);
});
