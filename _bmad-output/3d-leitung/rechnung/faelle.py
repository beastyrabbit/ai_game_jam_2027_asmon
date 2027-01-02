"""Drei Gegnerfälle aus gegner.json. Annahmen stehen in gegner.md."""
import json
from pathlib import Path

d = json.loads(Path(__file__).with_name("gegner.json").read_text())
k, n = d["karten"], d["netze"]


def satz(quelle, teil, side):
    return sum(k[f"{quelle}/{teil}_{c}/{side}"] for c in ("Color", "Normal", "ARCT"))


P2, B2 = satz("ue03", "Runner_Plate", 2048), satz("ue03", "Runner_Body", 2048)
P1, B1 = satz("ue03", "Runner_Plate", 1024), satz("ue03", "Runner_Body", 1024)
B5 = satz("ue03", "Runner_Body", 512)
K2 = satz("kopf06", "Head06", 2048)
boss = satz("boss", "Runner_Plate", 4096)
moos = sum(v for s, v in k.items() if "_Moss_" in s)
fein = sum(v for s, v in k.items() if "Relief" in s or "Detail" in s) - k["ue03/Runner_Moss_Relief/512"]
korn = k["kopf06/Head06_Hide/512"] + k["kopf06/Head06_Mineral/512"]
haut, saeure = k["ue03/Runner_Body_Color/2048"], k["ue03/Runner_Body_Color/1024"]
bosse = 2 * (boss + B2)
netz = sum(v["netz"] for v in n.values())
bewegung = sum(v["bewegung"] for v in n.values())
# Reserve für Zusatzformen wie in kernkosten-03: 12 Byte je Punkt, dort roh.
form = 3120804 + 1040268

karten = {
    # Läufer, Spucker, Hirte: Panzer und Körper. Schütze: Rüstung. Brut: Körper.
    "1": 3 * (P2 + B2) - haut + saeure + P2 + B2 + 2 * (fein + moos) + bosse,
    "2": 3 * (P2 + B2) - haut + B2 + fein + moos + bosse,
    "3": 3 * (P1 + B1) - haut // 4 + B5 + fein + moos + bosse,
}
# Kopf 06 fehlt in der alten Rechnung. Fall 3 braucht ihn, sonst sinkt der Kopf mit.
koepfe = {"1": 3 * K2 + korn, "2": 3 * K2 + korn, "3": 3 * K2 + korn}
kopfnetz = 3 * d["kopf06"]["netz"]
print("Bausteine MB", {a: round(b / 1e6, 2) for a, b in dict(P2=P2, B2=B2, P1=P1, B1=B1, B5=B5, K2=K2, boss=boss, moos=moos, fein=fein, korn=korn, netz=netz, bewegung=bewegung, form=form, kopfnetz=kopfnetz).items()})
for f in karten:
    ohne = karten[f] + netz + bewegung + form
    mit = ohne + koepfe[f] + kopfnetz
    print(f, "Karten %.2f Netze+Bew %.2f Summe %.2f | mit Köpfen Karten %.2f Netze %.2f Summe %.2f" % tuple(
        x / 1e6 for x in (karten[f], netz + bewegung + form, ohne, karten[f] + koepfe[f], netz + bewegung + form + kopfnetz, mit)))
