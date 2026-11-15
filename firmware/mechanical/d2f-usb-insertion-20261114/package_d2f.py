"""Orient and verify the two printable meshes, package this prototype revision."""
from pathlib import Path
import importlib.util,json,zipfile
P=Path(__file__).resolve().parent
s=importlib.util.spec_from_file_location('old_mesh_verifier',P.parent/'final-print-20261105/package_print.py')
m=importlib.util.module_from_spec(s);s.loader.exec_module(m);m.P=P
results=[m.process('Base_native_mm.stl','PRINT_Base_mm.stl','base'),m.process('Lid_native_mm.stl','PRINT_Lid_mm.stl','lid')]
cad=json.loads((P/'delivery.json').read_text())
for mesh,part in zip(results,cad['parts']):
 mesh.pop('strict_machine_fit',None)
 mesh['CAD_volume_mm3']=part['volume_mm3'];mesh['orientation']='floor down, external paddle included' if mesh['file']=='PRINT_Base_mm.stl' else 'lid outside face down'
 mesh['mesh_vs_CAD_volume_error_percent']=100*abs(abs(mesh['signed_mesh_volume_mm3'])-part['volume_mm3'])/part['volume_mm3']
 if not mesh['watertight_edge_manifold'] or mesh['mesh_vs_CAD_volume_error_percent']>1:raise RuntimeError('Mesh validation failed '+mesh['file'])
(P/'mesh-verification.json').write_text(json.dumps(results,indent=2))
files=['PRINT_Base_mm.stl','PRINT_Lid_mm.stl','Enclosure_Base.step','Removable_Lid.step','ZeroTrustUSB_D2F_Insertion_Prototype_EDITABLE.f3d','ASSEMBLY.txt','verification.json','delivery.json','mesh-verification.json','USB_D2F_External_Paddle_And_Port.png','USB_D2F_Interior_Slotted_Mount.png','USB_D2F_Whole_Base.png','Assembly_Preserved_Lid_Position.png','Omron_D2F_manufacturer.pdf']
with zipfile.ZipFile(P/'ZeroTrustUSB_D2F_FullySeated_Prototype_Package.zip','w',zipfile.ZIP_DEFLATED) as z:
 for name in files:z.write(P/name,name)
print(json.dumps({'mesh':results,'package':str(P/'ZeroTrustUSB_D2F_FullySeated_Prototype_Package.zip')},indent=2))
