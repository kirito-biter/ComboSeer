import os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get("SEER_ENGINE",ROOT.parent/"engine-merge")).resolve()
