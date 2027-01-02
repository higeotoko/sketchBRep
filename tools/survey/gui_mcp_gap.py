import re,glob,sys,collections
R=sys.argv[1]+'/'
rd=lambda p:open(p,encoding='utf-8').read()
h=rd(R+'src/core/include/sbr/doc/Modeler.h')
meth=set(re.findall(r'\b([a-z]\w+)\s*\(',h))
app={f:rd(f) for f in glob.glob(R+'src/app/*.cpp')+glob.glob(R+'src/app/*.h')}
api=''.join(rd(f) for f in glob.glob(R+'src/core/src/*Api*')+[R+'src/core/src/CommandHelp.cpp'])
calls=collections.defaultdict(lambda:collections.Counter())
for f,t in app.items():
    for m in re.finditer(r'(?:modeler\w*(?:\(\))?|\bm|model\w*(?:\(\))?)\s*(?:->|\.)\s*([a-z]\w+)\s*\(',t):
        if m[1] in meth: calls[m[1]][f.replace('\\','/').split('/')[-1]]+=1
print('modeler methods used in app',len(calls))
no=[k for k in sorted(calls) if not re.search(r'\b'+k+r'\s*\(',api)]
print('NOT in api:',len(no))
for k in no: print(' ',k,dict(calls[k]))
apionly=[k for k in sorted(meth) if re.search(r'(?:\bm|modeler\w*)\.'+k+r'\s*\(',api) and k not in calls and not any(re.search(r'\b'+k+r'\s*\(',t) for t in app.values())]
print('API only:',len(apionly)); print(' '.join(apionly))
