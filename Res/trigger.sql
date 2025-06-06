PRAGMA foreign_keys = OFF;

-- 1)
CREATE TRIGGER IF NOT EXISTS trg_item_group_delete
AFTER DELETE ON t_item_group
FOR EACH ROW
BEGIN
    DELETE FROM t_item
     WHERE item_group_id = OLD.id;

    DELETE FROM t_samp_type
     WHERE item_group_id = OLD.id;
END;


-- 2)
CREATE TRIGGER IF NOT EXISTS trg_item_delete
AFTER DELETE ON t_item
FOR EACH ROW
BEGIN
    DELETE FROM t_range
     WHERE item_id = OLD.id;

    DELETE FROM d_samp
     WHERE item_id = OLD.id;
END;


-- 3)
CREATE TRIGGER IF NOT EXISTS trg_samp_delete
AFTER DELETE ON d_samp
FOR EACH ROW
BEGIN
    DELETE FROM d_peak_value
     WHERE samp_id = OLD.id;
END;


PRAGMA foreign_keys = ON;

