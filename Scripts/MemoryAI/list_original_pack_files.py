import urllib.request,re,sys,html
for folder in sys.argv[1:]:
    data=urllib.request.urlopen('https://drive.google.com/drive/folders/'+folder).read().decode()
    print('FOLDER',folder)
    for fid,row in re.findall(r'<tr data-selectable data-id="([^"]+)"(.*?)</tr>',data,re.S):
        names=re.findall(r'<strong[^>]*>(.*?)</strong>',row,re.S)
        print(fid,html.unescape(re.sub('<[^>]+>','',names[0] if names else row[:120])))
