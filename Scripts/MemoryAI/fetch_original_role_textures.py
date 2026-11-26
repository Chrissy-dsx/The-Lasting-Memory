import urllib.request,pathlib,hashlib,json,struct
root=pathlib.Path(__file__).resolve().parents[2]
destination=root/'Content/WJYcomponent/MemoryAI/SourceModels/OriginalTextures'
destination.mkdir(exist_ok=True)
report={}
for name,texture_id,expected_size,source in [
 ('Chicken','1n0qsK8LVfjtpGJ8FBKAySLbfX4CzV9xF',(512,512),'https://quaternius.com/packs/cutemonsters.html'),
 ('Zombie','1NSJdgIIwWOXsrUzCz_c_QR05cI9y3W9H',(32,32),'https://quaternius.com/packs/animatedzombie.html')]:
    url='https://drive.google.com/thumbnail?id='+texture_id+'&sz=w4096'
    texture=urllib.request.urlopen(url,timeout=30).read()
    assert texture.startswith(b'\x89PNG\r\n\x1a\n'),name+' invalid PNG download'
    dimensions=struct.unpack('>II',texture[16:24])
    assert dimensions==expected_size,(name,dimensions)
    file=destination/(name+'_Original_BaseColor.png');file.write_bytes(texture)
    report[name]={'author':'Quaternius','source':source,'license':'CC0 1.0 Universal','public_image_url':url,'dimensions':dimensions,'texture_sha256':hashlib.sha256(texture).hexdigest(),'texture_file':str(file)}
    print(name,dimensions,len(texture),'texture bytes',flush=True)
(destination/'Sources_and_license.json').write_text(json.dumps(report,indent=2),encoding='utf8')
