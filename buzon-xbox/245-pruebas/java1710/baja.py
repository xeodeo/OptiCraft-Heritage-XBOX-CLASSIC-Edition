# baja del repositorio publico de Mojang las bibliotecas que faltan (sha1 del json oficial)
import json,os,sys,hashlib,urllib.request,zipfile
R=sys.argv[1]; D=sys.argv[2]; j=json.load(open(R+'/dl/1.7.10.json'))
def get(a,dst):
    if not os.path.exists(dst) or hashlib.sha1(open(dst,'rb').read()).hexdigest()!=a['sha1']:
        b=urllib.request.urlopen(a['url'],timeout=60).read(); assert hashlib.sha1(b).hexdigest()==a['sha1'],a['url']; open(dst,'wb').write(b)
for l in j['libraries']:
    d=l.get('downloads',{})
    if 'artifact' in d: get(d['artifact'],D+'/lib/'+os.path.basename(d['artifact']['path']))
    k=l.get('natives',{}).get('windows','').replace('${arch}','64')
    if k and k in d.get('classifiers',{}) and 'twitch' not in l['name']:
        p=D+'/nat/'+os.path.basename(d['classifiers'][k]['path']); get(d['classifiers'][k],p)
        for n in zipfile.ZipFile(p).namelist():
            if n.endswith('.dll') and '/' not in n: open(D+'/nat/'+n,'wb').write(zipfile.ZipFile(p).read(n))
print(len(os.listdir(D+'/lib')),os.listdir(D+'/nat'))
