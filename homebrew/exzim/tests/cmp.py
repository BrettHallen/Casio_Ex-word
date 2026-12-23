# Plays the same commands through zhost and dfrotz and compares the game text (whitespace and prompts ignored).
import subprocess,sys,re,os
def norm(s): return re.sub(r'\s+','',s.replace('>',''))
story,idx,cmds=sys.argv[1],int(sys.argv[2]),[l for l in open(sys.argv[3]).read().split('\n') if l]
inp='~N'*idx+('\nx' if 'ZORK3' in story else '')+('' if 'ZORK3' in story else '\n')+'\n'.join(cmds)+'\n'
o=subprocess.run(['./zhost'],input=inp,capture_output=True,text=True); 
if o.stderr: print(o.stderr[-600:])
a=o.stdout.split('QUIT ends.')[idx+1].split('[Press')[0]
b=subprocess.run(['/usr/games/dfrotz','-m','-w','250',story],input='\n'.join(cmds)+'\n',capture_output=True,text=True).stdout
b=b.split('\n',2)[2]
# drop dfrotz's status lines
b='\n'.join(l for l in b.split('\n') if not re.search(r'(Score|Moves): ',l))
pa=[norm(x) for x in re.split(r'\n>',a)]; pb=[norm(x) for x in re.split(r'\n>',b)]
A=norm(a);B=norm(b)
i=next((k for k in range(min(len(A),len(B))) if A[k]!=B[k]),min(len(A),len(B)))
print(os.path.basename(story),'chars',len(A),len(B),'same until',i)
if i<min(len(A),len(B)): print(' ours:',A[max(0,i-60):i+80]); print(' frotz:',B[max(0,i-60):i+80])
