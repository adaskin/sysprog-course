"""chat.py: a plain chat call. ONE request, ONE answer, no tools, no loop.

    python3 chat.py --base-url http://127.0.0.1:8765 "My C program segfaults. Fix it."
Compare with agent.py: same API, but the agent keeps calling it in a loop
and runs the tools the model asks for.
"""
import argparse

import agent

ap = argparse.ArgumentParser()
ap.add_argument("question", nargs="?", default="My C program segfaults. Fix it.")
ap.add_argument("--base-url")
args = ap.parse_args()

client = agent.make_client(args.base_url)
response = client.messages.create(
    model=agent.MODEL, max_tokens=16000,
    messages=[{"role": "user", "content": args.question}])
print("".join(b.text for b in response.content if b.type == "text"))
print("📊 1 call | tokens: %d in + %d out" % (response.usage.input_tokens, response.usage.output_tokens))
