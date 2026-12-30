"""Keep the original DeepSeek verification commands available."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import check_sessions


if __name__ == '__main__':
    args = sys.argv[1:]
    name = 'deepseek'
    if '--handoff' in args:
        args.remove('--handoff')
        name = 'deepseek-handoff'
    check_sessions.main([name, *args])
