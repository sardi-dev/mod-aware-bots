-- Zeppelin docks at deck level, matched by name and map instead of node id.
-- The 2026_10_15_00 corrections used the node ids of one travel node table, but the tables in use (the full dump
-- scripts/bots-db-setup.sh loads, and sql/playerbots/base) number their nodes differently, so those rows never reached
-- the docks and bots kept walking to the zeppelin origin, about 18 yd above the deck (for example a bot under Grom'gol's Purple Princess dock at z 31 aiming at
-- z 49.7). Same deck positions as 2026_10_15_00; absolute values, safe to run twice.
UPDATE `playerbots_travelnode` SET `x`=1833.5, `y`=-4391.5, `z`=135.3 WHERE `name`='Zeppelin (The Thundercaller)' AND `map_id`=1;
UPDATE `playerbots_travelnode` SET `x`=1880.8, `y`=-4435.3, `z`=135.3 WHERE `name`='Zeppelin (The Iron Eagle)' AND `map_id`=1;
UPDATE `playerbots_travelnode` SET `x`=1775.1, `y`=-4299.7, `z`=133.2 WHERE `name`='Zeppelin, Horde (The Mighty Wind)' AND `map_id`=1;
UPDATE `playerbots_travelnode` SET `x`=2062.38, `y`=292.998, `z`=97.1 WHERE `name`='Zeppelin (The Thundercaller)' AND `map_id`=0;
UPDATE `playerbots_travelnode` SET `x`=2062.6, `y`=235.264, `z`=100 WHERE `name`='Zeppelin (The Purple Princess)' AND `map_id`=0 AND `x` > 0;
UPDATE `playerbots_travelnode` SET `x`=2056.49, `y`=381.635, `z`=83 WHERE `name`='Zeppelin, Horde (Cloudkisser)' AND `map_id`=0;
UPDATE `playerbots_travelnode` SET `x`=-12464, `y`=231.565, `z`=31.9 WHERE `name`='Zeppelin (The Iron Eagle)' AND `map_id`=0;
UPDATE `playerbots_travelnode` SET `x`=-12406.9, `y`=211.838, `z`=31.9 WHERE `name`='Zeppelin (The Purple Princess)' AND `map_id`=0 AND `x` < 0;
UPDATE `playerbots_travelnode` SET `x`=1989.35, `y`=-6082.78, `z`=67.4 WHERE `name`='Zeppelin, Horde (Cloudkisser)' AND `map_id`=571;
UPDATE `playerbots_travelnode` SET `x`=2837.91, `y`=6187.44, `z`=122.2 WHERE `name`='Zeppelin, Horde (The Mighty Wind)' AND `map_id`=571;
