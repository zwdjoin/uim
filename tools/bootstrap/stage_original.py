"""Stage source bytes without approving or replacing a baseline."""
import argparse, hashlib, json, re, shutil
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('id');p.add_argument('version');p.add_argument('file',type=Path);p.add_argument('--source',required=True);a=p.parse_args()
if not re.fullmatch(r'UIM-(?:SPEC-00[1-9]|ARCH-00[12]|CONTRACT-001|TEST-001|PLAN-001|DEV-001)',a.id):p.error('invalid document id')
if not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+',a.version):p.error('invalid version')
b=a.file.read_bytes();b.decode('utf-8');h=hashlib.sha256(b).hexdigest()
if not b.strip() or b'MISSING_FULL_ORIGINAL' in b:p.error('empty or placeholder')
r=Path(__file__).resolve().parents[2];d=r/'specifications/history/staged'/a.id/a.version/h;d.mkdir(parents=True,exist_ok=False)
(d/'original.md').write_bytes(b)
(d/'provenance.json').write_text(json.dumps({'id':a.id,'version':a.version,'source':a.source,'sha256':h,'status':'PENDING_MANUAL_COMPLETENESS_REVIEW','approved':False},ensure_ascii=False,indent=2)+'\n')
print(d)
