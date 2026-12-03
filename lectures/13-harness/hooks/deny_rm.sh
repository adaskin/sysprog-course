#!/bin/sh
# deny_rm.sh: a pre-tool hook. The harness runs it as:
#     deny_rm.sh <tool> <arg1> <arg2> ...
# exit 0 = allow, exit 2 = block (the message is shown to the model).
case "$1" in
  rm)  echo "rm is not allowed, move files to trash/ instead"; exit 2 ;;
  sh)  for a in "$@"; do
         case "$a" in *curl*|*wget*) echo "no network from sh"; exit 2 ;; esac
       done ;;
esac
exit 0
