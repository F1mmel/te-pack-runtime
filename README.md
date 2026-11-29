# TE Pack Runtime

A Dusklight mod that turns a data file into Twilit Essentials Collection slots. TP Tools ("TE Mod Builder") copies the prebuilt libraries of this mod into every pack it creates, so making a pack does not need a compiler.

CI builds all platforms and publishes `te_pack_runtime.dusk` as a release; TP Tools downloads it from `releases/latest/download/te_pack_runtime.dusk`.

## res/pack.json

```json
{
  "format": 1,
  "collection": [
    {
      "kind": "sword",
      "name": "Training Stick",
      "description": "Text in the Collection menu.",
      "column": 0,
      "base_item": 255,
      "icon": "textures/training_stick.bti",
      "model_arc": "models/training_stick.arc",
      "model_file_id": 0,
      "sheath_file_id": 65535,
      "brk_file_id": 65535,
      "offset": [0, 0, 0],
      "rotation": [0, 0, 0],
      "scale": 1,
      "pad_color": 4294967295,
      "iron_boots_hide_feet": 1,
      "unlock_item": -1,
      "unlock_event": -1
    }
  ]
}
```

Fields map 1:1 onto `TwilitEssentialsCollectionSlotDesc` (see `include/twilit_essentials/collection.h`).

- `kind`: `sword`, `shield` or `tunic`.
- `icon`, `model_arc`: paths inside the pack's `res/`. `model_arc` can also be the name of a game object archive (e.g. `E_oc.arc`).
- `unlock_item`: slot only shows once the player has this item (`dComIfGs_isItemFirstBit`), -1 = always.
- `unlock_event`: slot only shows once this event flag is set (`dComIfGs_isEventBit`), -1 = always.

Needs Twilit Essentials with the Collection service 1.1; without it the pack does nothing.
