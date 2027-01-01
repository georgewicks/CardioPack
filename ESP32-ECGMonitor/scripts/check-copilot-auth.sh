#!/usr/bin/env bash
# Check the newest VS Code agent-host log for Copilot authentication failures.
#
# Exit status:
#   0 - healthy (no authentication failures found)
#   1 - authentication problem detected
#   2 - no agent-host log could be found
#
# The failure signatures below are the ones VS Code writes to agenthost.log
# when Copilot cannot resolve the signed-in account / model list:
#   - "Not authenticated"  (session.model.list fails)
#   - "session account could not be resolved"
#   - "did not report BYOK model" (resuming without the configured model)

set -u

RED=$'\033[0;31m'
GREEN=$'\033[0;32m'
BOLD=$'\033[1m'
NC=$'\033[0m'

# 1. Locate the most recently modified agenthost.log across VS Code installs
#    (stable "Code", "Code - Insiders", "Code - OSS", etc.).
LOG=""
for candidate in "$HOME"/.config/Code*/logs/*/agenthost.log; do
  [ -f "$candidate" ] || continue
  if [ -z "$LOG" ] || [ "$candidate" -nt "$LOG" ]; then
    LOG="$candidate"
  fi
done

if [ -z "$LOG" ]; then
  echo "COPILOT-AUTH-ERROR: no VS Code agent-host log found under ~/.config/Code*/logs/"
  echo
  echo "Open a Copilot chat in VS Code at least once, then run this task again."
  exit 2
fi

# 2. Count authentication-failure signatures in that log.
auth=$(grep -c -i "not authenticated" "$LOG" 2>/dev/null || true)
acct=$(grep -c "session account could not be resolved" "$LOG" 2>/dev/null || true)
byok=$(grep -c "did not report BYOK model" "$LOG" 2>/dev/null || true)

total=$((auth + acct + byok))

# 3. Print a clear verdict.
if [ "$total" -eq 0 ]; then
  echo "${BOLD}==============================================${NC}"
  echo "${BOLD}  Copilot auth health: ${GREEN}✅ OK${NC}"
  echo "${BOLD}==============================================${NC}"
  echo "Checked : $LOG"
  echo "Result  : no authentication failures found."
  exit 0
fi

echo "${BOLD}==============================================${NC}"
echo "${BOLD}  Copilot auth health: ${RED}❌ PROBLEM${NC}"
echo "${BOLD}==============================================${NC}"
echo "Checked : $LOG"
echo
[ "$auth" -gt 0 ] && echo "  - $auth x 'Not authenticated' (model list request failed)"
[ "$acct" -gt 0 ] && echo "  - $acct x 'session account could not be resolved'"
[ "$byok" -gt 0 ] && echo "  - $byok x BYOK model not reported (session resumed without it)"
echo
echo "  What this means: Copilot chat cannot resolve your signed-in"
echo "  account, so it has no model to talk to."
echo
echo "  Fix: sign out of Copilot and sign back in, then restart VS Code."
echo "  A VS Code restart alone usually clears it."
echo
echo "COPILOT-AUTH-ERROR: Copilot authentication failure detected (see above)."
exit 1
