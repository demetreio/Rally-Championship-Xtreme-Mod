"""Material classification for the original game data. Inputs are never changed."""
from pathlib import Path
from collections import Counter, defaultdict
import re, json, sys

base = Path(__file__).resolve().parent
source = base.parent/'texture_work'

def catalogue():
    entries = json.loads((source/'entries.json').read_text())
    items = defaultdict(list)
    for path, files in sorted(entries.items()):
        if not path.startswith('Levels/'):
            continue
        group=re.search(r'Levels/([a-z]+)',path,re.I)[1].lower()
        for i,name,key,w,h,f,m in files:
            items[key].append((group,name[:-4].lower(),path,i,w,h,f))
    return items

def review(items):
    free = sorted(k for k in items if items[k][0][6]==0x31545844)
    numbered = sorted((k for k in free if any(re.match('^tex[0-9]',n) for g,n,*_ in items[k])),key=lambda k:(items[k][0][1],k))
    others = sorted((k for k in free if k not in numbered and not re.match('^(lake[0-9]|dam anim|foam[0-9]|character|arctic_character|_usa_barrier)',items[k][0][1])),key=lambda k:(items[k][0][0],items[k][0][1],k))
    remainder = sorted((k for k in items if k not in free),key=lambda k:(items[k][0][0],items[k][0][1],k))
    selected = numbered + others + remainder
    with (base/'review.tsv').open('w',encoding='utf-8') as fp:
        for id,k in enumerate(selected):
            g,n,path,eid,w,h,f = items[k][0]
            print(id,k,g,n,w,h,f,sep='\t',file=fp)
    print("Numbered",len(numbered),"Other named",len(others),"Other formats",len(remainder))

RANGES = {
    "dirt": "0 83-95 97-108 163 221 264 269-270 286-287 314-331 353-354 362-363 382-385 445-446 451-453 492-493 500 510-517 527-534 551-552 564 579 652-659 710-713 777-778 857 875-886 930-933 943-947 971 974 1101 1381 1383 1385-1387 1389-1392 1424-1430 1440 1443-1452 1454 1470-1471 1475 1556 1628",
    "rock": "1-2 7-64 137-144 149-150 164-193 249-263 272-277 288-299 300-304 340-343 355-358 364-379 417-437 458-476 554-561 566-576 628-651 676-694 706-709 714-733 799-801 818-819 824-844 846-847 849-851 853-854 862 994-997 1025-1072 1076-1079 1082-1083 1086-1091 1093-1100 1102-1117 1124 1157-1158 1178-1179 1189 1217-1228 1275-1293 1314-1315 1362-1363 1367 1458-1459 1476-1516 1528-1532 1573-1580 1608-1609 1639-1640 1692-1722 1752-1753",
    "grass": "65-70 96 145 148 194-220 222-248 265-268 271 278 280-283 285 305 309 313 335 344-352 359-361 380-381 386 388-395 477-478 494 501-509 541-548 549-550 553 562-563 565 577-578 584-591 618-627 660-675 695-705 734-747 767-772 775-776 782-787 845 848 852 855-856 858-861 872-874 925-929 937-938 960-961 970 972-973 975 1007 1011-1012 1016 1073-1075 1080-1081 1084-1085 1092 1118-1123 1126 1377-1380 1397-1398 1404-1405 1410 1422 1472-1474 1526 1533-1543 1554 1668-1670",
    "gravel": "71-82 146-147 155-162 396-416 447-450 495-499 518-526 535-540 580-583 617 749-766 773-774 779-780 788 817 917 939-942 1125 1127-1129 1213-1216 1239-1242 1597-1598 1671-1679 1686-1691",
    "asphalt": "109-136 279 284 306-308 310-312 489-491 748 919-920 1008-1010 1013-1015 1017-1024 1259 1262 1312 1393 1455-1457 1460-1467 1552-1553 1636 1648-1649 1723-1726 1766-1769",
    "snow": "1210-1212 1229-1236 1260-1261 1263-1269 1271-1274 1304-1310 1770-1773",
    "ice": "1250-1258 1270 1295-1303",
    "sand": "1408-1409 1441-1442 1453 1517-1525 1527"
}


def create_manifest(items):
    """Assign the dominant material observed in each labeled original mip."""
    from hashlib import sha256
    names = [line.split('\t')[1] for line in (base/'review.tsv').read_text(encoding='utf-8').splitlines()]
    if sha256(''.join(names).encode()).hexdigest() != '1c35bd972b54cbb6474ba91bc271e4a48a8ca896bdecfde5240beb3fe8cc373f':
        raise ValueError("This is not the inspected texture set")
    labels = {}
    for label,ranges in RANGES.items():
        for token in ranges.split():
            bounds = [int(x) for x in token.split('-')]
            for idx in range(bounds[0],bounds[-1]+1):
                key = names[idx]
                if key in labels:
                    raise ValueError(f"Conflicting material at {idx}")
                labels[key]=label
    (base/'materials.json').write_text(json.dumps(labels,indent=2,sort_keys=True),encoding='utf-8')
    # These USA3 DXT3 tiles have an alpha margin. Use only if the material
    # processing retains authored coverage.
    usa3 = ('gravel','dirt','rock','dirt','gravel','sand','rock','rock','dirt','dirt',
            'grass','rock','rock','grass','dirt','dirt','dirt')
    extended = labels.copy()
    extended.update({names[idx]: tag for idx,tag in enumerate(usa3,2356)})
    (base/'materials_plus.json').write_text(json.dumps(extended,indent=2,sort_keys=True),encoding='utf-8')
    print(Counter(labels.values()))
    groups=defaultdict(Counter)
    for k,label in labels.items():
        for group,n,path,i,w,h,fmt in items[k]:
            groups[group][label]+=1
    for group in sorted(groups):
        print(group,groups[group])
    return labels

if __name__ == '__main__':
    items = catalogue()
    review(items)
    create_manifest(items)
