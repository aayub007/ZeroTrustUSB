import urllib.request,pathlib,json,hashlib
root=pathlib.Path('mechanical/display-2050-lid')
base='https://raw.githubusercontent.com/adafruit/3.5inch-TFT-Breakout-PCB/master/'
for remote,local in [('Adafruit%203.5in%20480x320%20Resistive%20Touch.brd','Adafruit_2050_Resistive_Source.brd'),('README.md','MANUFACTURER_README.md'),('license.txt','MANUFACTURER_LICENSE.txt')]:
 req=urllib.request.Request(base+remote,headers={'User-Agent':'ZeroTrustUSB mechanical CAD research'})
 data=urllib.request.urlopen(req,timeout=40).read();(root/local).write_bytes(data);print(local,len(data),hashlib.sha256(data).hexdigest())
