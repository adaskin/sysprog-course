"""swarm.py: many agents at once (orchestrator-worker / map-reduce).

    python3 fake_llm_server.py &
    python3 swarm.py --base-url http://127.0.0.1:8765 --workers 1    # one after another
    python3 swarm.py --base-url http://127.0.0.1:8765 --workers 8    # all in parallel
    python3 swarm.py --base-url http://127.0.0.1:8765 --single       # ONE agent, one context

The orchestrator here is plain code (a "workflow"): it splits the job, starts one
worker agent per log file, each with its OWN fresh context, then asks one more
agent to merge the short reports. Compare wall time and tokens.
"""
import argparse
import pathlib
import random
import time
from concurrent.futures import ThreadPoolExecutor

import agent


def make_logs(folder, n):
    """Some fake service logs, a few ERROR lines in each."""
    rnd = random.Random(42)
    folder.mkdir(exist_ok=True)
    names = []
    for i in range(n):
        name = "service%d.log" % i
        lines = ["%s request %d %s" % ("ERROR" if rnd.random() < 0.1 * (i % 4) else "INFO", j,
                                       "x" * rnd.randint(10, 60)) for j in range(200)]
        (folder / name).write_text("\n".join(lines) + "\n")
        names.append(name)
    return names


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base-url")
    ap.add_argument("--workers", type=int, default=8, help="how many agents run at once")
    ap.add_argument("--files", type=int, default=8)
    ap.add_argument("--single", action="store_true", help="one agent reads all files itself")
    args = ap.parse_args()

    agent.WORKSPACE = pathlib.Path("swarm_ws").resolve()
    names = make_logs(agent.WORKSPACE, args.files)
    client = agent.make_client(args.base_url)
    metrics = agent.Metrics()       # shared by all workers: += on ints is fine under the GIL
                                    # for this demo, but think about lecture 7-8!

    def worker(name):               # map: one agent per file, fresh context each
        report = agent.run_agent(client, "You are a log worker. Read one file and report counts.",
                                 "Summarize FILE: %s" % name, metrics, verbose=False)
        print("   👷 %-14s %s" % (name, report))
        return "%s: %s" % (name, report)

    t0 = time.time()
    if args.single:                 # no swarm: one agent, every file piles up in ONE context
        final = agent.run_agent(client, "You are a log analyst.",
                                "Count the ERROR lines in FILES: " + " ".join(names), metrics,
                                verbose=False)
        print("🧍 one agent -> %s" % final)
        print("📊 %d model calls | tokens: %d in + %d out | ~$%.4f | wall time %.2f s" % (
            metrics.steps, metrics.input_tokens, metrics.output_tokens, metrics.cost(),
            time.time() - t0))
        return
    with ThreadPoolExecutor(max_workers=args.workers) as pool:   # a worker pool (lecture 8)
        reports = list(pool.map(worker, names))
    # reduce: one more agent merges the reports (only the short reports, not the logs!)
    final = agent.run_agent(client, "You are a summarizer.", "\n".join(reports), metrics,
                            verbose=False)
    print("🐝 %d workers in parallel -> %s" % (args.workers, final))
    print("📊 %d model calls | tokens: %d in + %d out | ~$%.4f | wall time %.2f s" % (
        metrics.steps, metrics.input_tokens, metrics.output_tokens, metrics.cost(),
        time.time() - t0))


if __name__ == "__main__":
    main()
