import banco_cad as B, itertools, cadquery as cq
def mampara(lado):
    m = B.pie_mampara().rotate((0,0,0),(0,1,0),90)   # panel paralelo al eje X
    bb=m.val().BoundingBox()
    return m.translate((40-(bb.xmin+bb.xmax)/2, 0, lado*90-(bb.zmin+bb.zmax)/2))
P = {n: getattr(B,n)() for n in ['torre','bloque','placa','tope_frontal','soporte_rpm','charola','base']}
P['tope_par_p']=B.tope_par(1); P['tope_par_n']=B.tope_par(-1)
P['mamp_p']=mampara(1); P['mamp_n']=mampara(-1)
P['motor']=B.motor(); P['iman']=B.iman()
for c in (B.CELL_E,B.CELL_T1,B.CELL_T2): P[c['name']]=c['solid']
Z={c['name']:c['zona'] for c in (B.CELL_E,B.CELL_T1,B.CELL_T2)}
def vol(a,b):
    try: return a.intersect(b).val().Volume()
    except Exception: return 0.0
names=list(P); bad=0
for a,b in itertools.combinations(names,2):
    v=vol(P[a],P[b])
    if v>0.5: print("  CHOQUE",a,b,round(v,1)); bad+=1
for zn,z in Z.items():
    for n in names:
        if n!=zn:
            v=vol(z,P[n])
            if v>0.5: print("  ZONA",zn,n,round(v,1)); bad+=1
H=B.helice_volumen()
for n in names:
    v=vol(H,P[n])
    if v>0.5: print("  HELICE",n,round(v,1))
# separaciones criticas (mm): tope vs brazo, bloque vs tope trasero y frontal
def dist(a,b): return P[a].val().distance(P[b].val()) if hasattr(P[a].val(),'distance') else None
print("dist brazo/placa -> tope_par:", round(P['placa'].val().distance(P['tope_par_p'].val()),2))
print("dist bloque -> tope_frontal:", round(P['bloque'].val().distance(P['tope_frontal'].val()),2))
print("dist bloque -> torre (rigido por celda):", round(P['bloque'].val().distance(P['torre'].val()),2))
print("dist helice-guardia (mampara):", round(P['mamp_p'].val().distance(H.val()),2))
print("choques totales:",bad)
