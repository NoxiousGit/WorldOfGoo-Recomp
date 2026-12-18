from pathlib import Path
import json,hashlib
root=Path(__file__).resolve().parents[1]
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
files={p.relative_to(root).as_posix():sha(p) for p in sorted(root.rglob('*')) if p.is_file() and p!=root/'manifest.json' and not p.is_relative_to(root/'builder09/runtime') and '__pycache__' not in p.parts and not p.is_relative_to(root/'BuilderData') and not p.is_relative_to(root/'BuilderOutput')}
(root/'manifest.json').write_text(json.dumps(dict(version='1.0',files=files),indent=1))
