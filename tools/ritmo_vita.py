# Ritmo segundo a segundo de un vsrunner.log de la Vita. Uso: ritmo_vita.py LOG
import re,sys
print('pasos  logica  dibujo  max   espera_gpu  lotes vertices  tipo')
for l in open(sys.argv[1],encoding='utf-8',errors='replace'):
    m=re.search(r'\[perf\] \[([\w-]+)\] \w+ fps (\d+) .*logica ([\d.]+)/.*render ([\d.]+)/(\d+) ms \| espera gpu ([\d.]+).*draws (\d+) \(flush ([\d.]+) ms, (\d+) vert',l)
    if m: print(f'{m[2]:>4} {m[3]:>7} {m[4]:>7} {m[5]:>5} {m[6]:>8} {m[7]:>8} {m[9]:>7}   {m[1]}')
    elif '[raro]' not in l and ('MODS' in l or 'relojes' in l or '[guion]' in l or 'descart' in l or 'saltad' in l): print('   ',l.strip()[:150])
