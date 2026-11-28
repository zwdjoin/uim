import subprocess,sys
from pathlib import Path
r=Path(__file__).resolve().parent
for f in ['check_environment.py','validate.py','check_vectors.py']:
    subprocess.run([sys.executable,str(r/f)],check=True)
print('Bootstrap inspection complete. M0 source recovery may begin manually; automated execution and freeze remain BLOCKED.')
