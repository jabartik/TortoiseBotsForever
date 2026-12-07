# gearup-pool fixture

`gearup-pool.tsv` is the classic blue and green gear ForeverCore's item data holds in the band the gear index offers: every armour and
weapon row under item id 25000 with quality 2 or 3 and no expansion requirement. It is a snapshot so `tools/test_gearup_sets.cpp` can
walk every class, role and level band without a running server; it is not read by the game.

Columns: `id`, `item_class`, `subclass`, `inventory_type`, `quality`, `item_level`, `required_level`, `allowable_class`.

Regenerate it against a server's hotfixes database when the world data changes:

```sql
SELECT s.ID, i.ClassID, i.SubclassID, s.InventoryType, s.OverallQualityID, s.ItemLevel, s.RequiredLevel, s.AllowableClass
FROM hotfixes.item_sparse s
JOIN hotfixes.item i ON i.ID = s.ID
WHERE s.ID < 25000 AND i.ClassID IN (2, 4) AND s.OverallQualityID IN (2, 3) AND s.ExpansionID = 0
ORDER BY s.ID;
```

Write the rows below the header line, tab separated, and run `g++ -std=c++17 -Wall -Wextra -I. tools/test_gearup_sets.cpp -o /tmp/test_gearup_sets && /tmp/test_gearup_sets`.
