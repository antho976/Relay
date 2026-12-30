import json,sys,glob,os
d=sys.argv[1]
for p in sorted(glob.glob(f'{d}/*.build')):
    n=os.path.basename(p)[:-6]; t=open(p).read(); t=t[t.index('{\n'):]; j=json.loads(t)
    for a in j.get('assets',[]):
        l=[f for f in a.get('findings',[]) if f['check'].startswith('bake')]
        print('%-7s %5d ms %s'%(n,a['ms'],'' if l else 'nothing'))
        for f in l: print('    ',f['check'],'|',f['message'],'|',f['fix'] if len(sys.argv)>2 else '')
