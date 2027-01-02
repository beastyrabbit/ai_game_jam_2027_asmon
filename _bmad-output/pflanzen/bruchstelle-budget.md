# Wald, Boden und Straßen · Größenprobe

**Ich würde B mit der Mischauflösung ausliefern, sofern der Unreal-Cook das Budget bestätigt.** Sie erhält mehr Struktur im Schlamm und an den Wurzeln als die einheitliche 1024er-Fassung. An der Sperre werden kleine Lackschäden weicher. Aus einem halben Meter fehlen Betonkörnung, Rostflecken und feine Blattadern. Die Stahlrippen bleiben in allen drei Bildern kantig.

![Links der bisherige Stand von B, in der Mitte 1024 und rechts die Mischung](bilder/Budget-Auge.webp)

[Zwei Meter](bilder/Budget-ZweiMeter.webp) · [Blatt aus etwa 50 cm](bilder/Budget-Blatt.webp) · [Bruchkante aus etwa 50 cm](bilder/Budget-Bruch.webp)

## Texturen der 8-m-Probe

| Fassung B | Karten einschließlich Mips | ZIP nur für diese Karten |
|---|---:|---:|
| Bisher 2048 und 4096 | 520,0 MiB | 364,89 MB |
| Alle 1024 | 100,0 MiB | 77,27 MB |
| Mischung | 53,7 MiB | 44,77 MB |

Gleiche Kameras, Beleuchtung und Nahstufe wie in der [Messprobe](bruchstelle-unreal.md). Links steht das bisherige Cycles-Bild aus den Originalkarten. Die beiden neuen Bilder verwenden wieder eingelesene BC-Karten. In beiden wurden die Blätter abgedunkelt, das Durchlicht reduziert und die Lochränder am Mesh geglättet. Der Vergleich zur linken Spalte enthält also auch diese Änderungen. Für die Größenmessung wurden alle drei Fassungen mit Pillow in BC1 für Farbe, BC5 für Normalen und BC3 für ACTR bis 1 × 1 gepackt und mit Deflate komprimiert.

Die Mischung verwendet 2048 für Boden und eine gemeinsame Borke mit Farbvariation, 1024 für Straßenplatten und je Blattfeld inklusive Rand im 2048er-Atlas, 512 für Kleinteile. Eine wiederholte Detailkarte ergänzt Boden, Beton und Borke. Vier Struktursets bedienen 15 kleine Oberflächen mit eigenen Farb-, Metall- und Rauheitswerten. Die Pfütze bleibt separat.

## Was in die 120 MB passt

Das lokale **Testarchiv misst 116,14 MB**. Für das Ziel von 120.000.000 Byte bleiben 3,86 MB. Die BC-Nutzdaten einschließlich zusätzlicher Blattfarben und Straßenkarten belegen 62,5 MiB vor Deflate. Die sieben vorhandenen Geländemasken und Höhenkarten stecken separat als PNG im Geländeposten.

| Inhalt | Gepackt in MB |
|---|---:|
| Karten der Mischung, zwei zusätzliche Farbatlanten und Straßenkarten | 51,65 |
| Geometrie der Probe mit den Detailstufen von B | 14,71 |
| 47 Straßen- und Wegmodelle und Gelände aus 0f32cc65 | 27,47 |
| Drei Stämme, Kronen, Fernmodelle und fünf weitere Pflanzen | 16,37 |
| Platzierungsdaten, Beschreibungen und Archivverwaltung | 5,94 |

Das Archiv ist eine Größenprobe. Zu den drei Pflanzen der Probe kommen fünf bestehende Pflanzenmodelle. Die zusätzlichen Atlasfelder sind Farbvarianten. Stamm- und Kronenmodelle stammen aus dem bestehenden Kernwald. Für die Probe wurden Positionen mit 16 Bit je Achse, UVs mit halber Genauigkeit, Indizes und Materialplätze als Differenzen gespeichert. Normalen und Tangenten müssten beim Laden neu aufgebaut werden. Die Vergleichsbilder verwenden die zurückgelesenen FBX-Daten vor dieser Quantisierung. Der Test enthält weder fertige Unreal-Assets noch deren Shader, Kollision und Laufzeitdaten. Erst ein isolierter Cook kann die Einhaltung des Limits bestätigen.

Die Messung und Bilder entstanden mit OpenAI Codex (GPT-6.3-Astra), Blender 5.3.1, Cycles, Python, NumPy und Pillow aus den [dokumentierten Projektquellen](ki-und-assets.md). Keine neuen Fremdassets. Nur die vier Vergleichsbilder und dieser Bericht liegen neu im Repository.
