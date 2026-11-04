import banco_cad as B, cadquery as cq, os, sys
sys.path.insert(0,'.')
OUT='/mnt/user-data/outputs/banco_3d_v3'; os.makedirs(OUT+'/stl',exist_ok=True); os.makedirs(OUT+'/step',exist_ok=True)
def mampara(lado):
    m = B.pie_mampara().rotate((0,0,0),(0,1,0),90); bb=m.val().BoundingBox()
    return m.translate((40-(bb.xmin+bb.xmax)/2,0,lado*90-(bb.zmin+bb.zmax)/2))
# (nombre, solido, color RGB, material, imprimir_en_vertical?)
imp = {
 '01_base':(B.base(),(0.55,0.58,0.62)),
 '02_torre_empuje':(B.torre(),(0.15,0.45,0.85)),
 '03_bloque_torque':(B.bloque(),(0.15,0.45,0.85)),
 '04_placa_motor':(B.placa(),(0.95,0.45,0.10)),
 '05_tope_frontal':(B.tope_frontal(),(0.85,0.2,0.2)),
 '06_tope_torque_A':(B.tope_par(1),(0.85,0.2,0.2)),
 '07_tope_torque_B':(B.tope_par(-1),(0.85,0.2,0.2)),
 '08_soporte_rpm':(B.soporte_rpm(),(0.2,0.7,0.35)),
 '09_charola_electronica':(B.charola(),(0.5,0.3,0.7)),
 '10_pie_mampara_A':(B.pie_mampara(),(0.3,0.3,0.3)),
 '11_polea_calibracion':(B.polea_cal(),(0.9,0.75,0.1)),
 '12_barra_calibracion':(B.barra_cal(),(0.9,0.75,0.1)),
}
for n,(s,c) in imp.items():
    cq.exporters.export(s,f'{OUT}/stl/{n}.stl',tolerance=0.05,angularTolerance=0.1)
    cq.exporters.export(s,f'{OUT}/step/{n}.step')
# ensamble coloreado (solo operacion)
asm=cq.Assembly(name='banco_motores_v3')
def add(n,s,c): asm.add(s,name=n,color=cq.Color(*c))
for n in ['01_base','02_torre_empuje','03_bloque_torque','04_placa_motor','05_tope_frontal','06_tope_torque_A','07_tope_torque_B','08_soporte_rpm']:
    add(n,imp[n][0],imp[n][1])
# charola: sobre la base, a un lado (no interfiere): se coloca en Y=0 (sobre la base)
add('09_charola',imp['09_charola_electronica'][0],imp['09_charola_electronica'][1])
for i,l in enumerate((1,-1)): add(f'10_mampara_{i}',mampara(l),(0.3,0.3,0.3))
for c,col in ((B.CELL_E,(0.75,0.75,0.78)),(B.CELL_T1,(0.75,0.75,0.78)),(B.CELL_T2,(0.75,0.75,0.78))):
    add(c['name'],c['solid'],col)
add('motor_referencia',B.motor(),(0.1,0.1,0.1)); add('iman',B.iman(),(0.9,0.1,0.1))
asm.save(f'{OUT}/ensamble_banco_v3.step')
# STL combinado para render
comp=cq.Compound.makeCompound([c.obj if hasattr(c,'obj') else c for c in []]) if False else None
print('ok')
