# Design Rationale

## 1. Partition-based (not raw addresses)
Named partitions prevent address errors. Libraries reference partitions by index, never raw addresses. Partition table is defined once in app init.

## 2. Storage type awareness
NOR flash needs erase-before-write. EEPROM/FRAM/RAM don't. The abstraction handles this transparently — erase() does the right thing per type.

## 3. Single driver, multiple partitions
One SPI flash chip can have config, log, spool, and boot partitions. One driver serves all of them.

## 4. Stats for wear monitoring
Every read/write/erase is counted per partition. Feed into microhealth as a metric to detect excessive wear.

## 5. CRC over region
Compute CRC without reading entire partition into RAM. Reads in 64-byte chunks. Same CRC32 algorithm as microconf and microboot.

| Decision | Gains | Costs |
|----------|-------|-------|
| Partition table | Safety, naming | Max 8 partitions |
| Type-aware erase | Transparent semantics | Type enum per partition |
| Single driver | One init, shared HW | All partitions on same chip |
| Stats | Wear monitoring | 20 bytes per partition |
