import os,json
from build_wide import B,adsk,FOLDER,activate,check_health,RFID

def update():
    activate();b=B();d=b.d
    old='RFID_SideWall_ASIN_B07VLDSYRW_ASSUMED_60x40x10_NoVerifiedMounts'
    c=b.component(old)
    path=os.path.join(FOLDER,'Before_RFID_UserPDF_Dimensions_BACKUP.f3d')
    if not os.path.exists(path) and not d.exportManager.execute(d.exportManager.createFusionArchiveExportOptions(path)):raise RuntimeError('Backup failed')
    if not b.doc.save('Checkpoint before user-supplied MFRC522 documented dimensions'):raise RuntimeError('Checkpoint save failed')
    source='https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/5531/4411_CN0090%20other%20related%20document%20%281%29.pdf'
    for n,v in [('rfid_documented_length','59.9 mm'),('rfid_documented_vertical_height','39.7 mm')]:b.p(n,v,'User-supplied SunFounder MFRC522 module PDF, page 2. Outline dimensions only; board revision, populated height, edge geometry and mounts unverified. '+source)
    d.userParameters.itemByName('rfid_assumed_length').expression='rfid_documented_length'
    d.userParameters.itemByName('rfid_assumed_vertical_height').expression='rfid_documented_vertical_height'
    for n in ['rfid_assumed_length','rfid_assumed_vertical_height']:d.userParameters.itemByName(n).comment='Legacy parameter name retained for feature compatibility; value now references user-supplied PDF page 2 dimensions. No detailed outline, hole pattern or populated depth provided.'
    c.name=RFID;c.bRepBodies.item(0).name='DOCUMENTED_59p9x39p7_Rectangular_Outline_ASSUMED_10mm_Depth'
    c.features.extrudeFeatures.item(0).name='RFID_PDF_Outline_With_ASSUMED_Populated_Depth'
    c.sketches.item(0).name='RFID_PDF_59p9x39p7_Envelope_Sketch'
    d.computeAll()
    if check_health(d):raise RuntimeError(str(check_health(d)))
    data={'source':source,'document_title':'SunFounder MFRC522 RFID Module','source_page_one_based':2,'reader_outline_mm':[59.9,39.7],'card_outline_mm':[85.5,54],'key_fob_envelope_mm':[28,35.3,4],'reader_populated_depth_mm':None,'reader_hole_diameter_and_positions':None,'reader_connector_location_and_access':None,'CAD_assumed_depth_mm':10,'identity_note':'User supplied this module document for their RFID hardware; prior Amazon ASIN identification is retained historically. Exact delivered revision is not established by the document.','schematic_and_firmware_changed':False}
    with open(os.path.join(FOLDER,'rfid-user-source.json'),'w') as f:json.dump(data,f,indent=2)
    print('RFID outline updated to PDF dimensions; depth and mounts remain unverified.')
