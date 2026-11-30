    // Subsystem: Inventory stacking, item consumption, crafting, and slot selection.
    // Function comments describe each method's responsibility and its place in the game systems.

    // Adds items to existing stacks or empty inventory slots.
    bool addItem(uint8_t id, int n) {
        if (!id || n <= 0)
            return true;
        for (auto& i : inventory)
            if (i.id == id && i.count > 0 && i.count < 64 && n > 0) {
                int add = std::min(64 - i.count, n);
                i.count += add;
                n -= add;
            }
        while (n > 0) {
            auto it = std::find_if(
                inventory.begin(), inventory.end(), [](const Item& i) { return i.count <= 0; });
            if (it == inventory.end()) {
                status = "Inventory full";
                statusFrames = 90;
                return false;
            }
            int put = std::min(64, n);
            *it = {id, put};
            n -= put;
        }
        return true;
    }
    // Returns the block ID currently selected for placement.
    uint8_t selectedBlock() const {
        return inventory[selected].count ? inventory[selected].id : 1;
    }
    // Consumes one item from the selected slot in survival mode.
    void consumeSelected() {
        if (!creativeMode && inventory[selected].count > 0 && --inventory[selected].count == 0)
            inventory[selected].id = 0;
    }
    // Counts all inventory items matching the requested ID.
    int itemCount(uint8_t id) const {
        int n = 0;
        for (const auto& i : inventory)
            if (i.id == id)
                n += i.count;
        return n;
    }
    // Consumes a requested quantity unless creative mode is enabled.
    bool consumeItem(uint8_t id, int amount) {
        if (creativeMode)
            return true;
        if (itemCount(id) < amount)
            return false;
        for (auto& i : inventory)
            if (i.id == id && amount > 0) {
                int n = std::min(amount, i.count);
                i.count -= n;
                amount -= n;
                if (!i.count)
                    i.id = 0;
            }
        return amount == 0;
    }
    // Crafting recipes follow Luanti's shaped-grid model: ingredient position matters,
    // the recipe is normalized against the grid, and the result is produced from grid contents.
    struct CraftRecipe {
        std::array<uint8_t, 9> pattern;
        uint8_t result;
        int count;
        bool tableOnly;
        const char* name;
    };
    std::array<Item, 9> craftingGrid{};
    int dragCraftSlot = -1;
    static const std::array<CraftRecipe, 7>& craftingRecipes() {
        static const std::array<CraftRecipe, 7> recipes{{
            {{{4, 0, 0, 0, 0, 0, 0, 0, 0}}, 6, 4, false, "PLANKS"},
            {{{6, 0, 0, 7, 0, 0, 0, 0, 0}}, 7, 4, false, "STICKS"},
            {{{6, 6, 0, 6, 6, 0, 0, 0, 0}}, 8, 1, false, "CRAFTING TABLE"},
            {{{6, 6, 0, 6, 7, 0, 0, 7, 0}}, 15, 1, true, "WOODEN AXE"},
            {{{6, 6, 6, 0, 7, 0, 0, 7, 0}}, 16, 1, true, "WOODEN PICKAXE"},
            {{{17, 17, 17, 17, 17, 17, 17, 17, 17}}, 14, 1, true, "IRON BLOCK"},
            {{{6, 6, 6, 7, 7, 0, 0, 0, 0}}, 18, 1, true, "BED"},
        }};
        return recipes;
    }
    bool hasInventorySpace(uint8_t id, int amount) const {
        int capacity = 0;
        for (const auto& slot : inventory) {
            if (slot.count <= 0)
                capacity += 64;
            else if (slot.id == id)
                capacity += std::max(0, 64 - std::min(64, slot.count));
        }
        return capacity >= amount;
    }
    // Matches shaped recipes at any grid offset and in either horizontal orientation.
    bool recipeMatches(const CraftRecipe& recipe, std::array<bool, 9>& consumed) const {
        consumed.fill(false);
        const int side = craftingTableOpen ? 3 : 2;
        int minX = 3, minY = 3, maxX = -1, maxY = -1;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                if (recipe.pattern[row * 3 + col]) {
                    minX = std::min(minX, col);
                    minY = std::min(minY, row);
                    maxX = std::max(maxX, col);
                    maxY = std::max(maxY, row);
                }
        if (maxX < minX || maxY < minY)
            return false;
        const int patternW = maxX - minX + 1, patternH = maxY - minY + 1;
        if (patternW > side || patternH > side)
            return false;
        for (int mirror = 0; mirror < 2; ++mirror)
            for (int offsetY = 0; offsetY <= side - patternH; ++offsetY)
                for (int offsetX = 0; offsetX <= side - patternW; ++offsetX) {
                    bool match = true;
                    std::array<bool, 9> candidate{};
                    for (int row = 0; row < 3 && match; ++row)
                        for (int col = 0; col < 3; ++col) {
                            const int index = row * 3 + col;
                            const uint8_t actual = craftingGrid[index].count > 0
                                                       ? craftingGrid[index].id
                                                       : 0;
                            uint8_t expected = 0;
                            if (row < side && col < side &&
                                row >= offsetY && row < offsetY + patternH &&
                                col >= offsetX && col < offsetX + patternW) {
                                const int px = mirror ? maxX - (col - offsetX) + minX
                                                      : minX + (col - offsetX);
                                const int py = minY + (row - offsetY);
                                expected = recipe.pattern[py * 3 + px];
                            }
                            if (actual != expected) {
                                match = false;
                                break;
                            }
                            if (expected)
                                candidate[index] = true;
                        }
                    if (match) {
                        consumed = candidate;
                        return true;
                    }
                }
        return false;
    }
    // Returns a matching recipe only when the crafting-grid size permits it.
    const CraftRecipe* craftingResult() const {
        std::array<bool, 9> consumed{};
        for (const auto& recipe : craftingRecipes())
            if ((!recipe.tableOnly || craftingTableOpen) && recipeMatches(recipe, consumed))
                return &recipe;
        return nullptr;
    }
    // Crafts one result from the grid, consuming one item from each occupied pattern cell.
    void craftFromGrid() {
        const CraftRecipe* recipe = craftingResult();
        if (!recipe) {
            status = "NO MATCHING RECIPE";
            statusFrames = 70;
            return;
        }
        if (!hasInventorySpace(recipe->result, recipe->count)) {
            status = "INVENTORY FULL";
            statusFrames = 90;
            return;
        }
        if (!addItem(recipe->result, recipe->count))
            return;
        std::array<bool, 9> consumed{};
        recipeMatches(*recipe, consumed);
        for (int i = 0; i < 9; ++i) {
            if (consumed[i] && craftingGrid[i].count > 0) {
                --craftingGrid[i].count;
                if (!craftingGrid[i].count)
                    craftingGrid[i].id = 0;
            }
        }
        status = std::string("CRAFTED: ") + recipe->name;
        statusFrames = 90;
    }
    // Returns remaining grid contents to the inventory; overflow is dropped safely.
    void returnCraftingItems() {
        for (auto& slot : craftingGrid) {
            if (slot.count <= 0)
                continue;
            Item remaining = slot;
            if (!addItem(remaining.id, remaining.count))
                spawnDroppedItem(remaining.id, px, feet + .8f, pz, remaining.count);
            slot = {};
        }
        dragCraftSlot = -1;
    }
    // Maps normalized screen coordinates to a personal 2x2 or table 3x3 grid slot.
    int craftingSlotAt(float x, float y) const {
        const int side = craftingTableOpen ? 3 : 2;
        const float cell = craftingTableOpen ? .055f : .078f;
        const float step = craftingTableOpen ? .065f : .090f;
        const float left = .43f, top = .26f;
        for (int row = 0; row < side; ++row)
            for (int col = 0; col < side; ++col) {
                float bx = left + col * step, by = top - row * step;
                if (x >= bx && x <= bx + cell && y >= by - cell && y <= by)
                    return row * 3 + col;
            }
        return -1;
    }
    bool craftingResultAt(float x, float y) const {
        return x >= .66f && x <= .75f && y >= .10f && y <= .20f;
    }
    // Maps a screen coordinate to an inventory slot index.
    int inventorySlotAt(float x, float y) const {
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 5; c++) {
                float bx = -.58f + c * .235f, by = .30f - r * .245f;
                if (x >= bx && x <= bx + .19f && y >= by - .19f && y <= by + .02f)
                    return r * 5 + c;
            }
        return -1;
    }
    // Maps a screen coordinate to an inventory slot index.
    int inventorySlotAt(float x, float y) const {
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 5; c++) {
                float bx = -.58f + c * .235f, by = .30f - r * .245f;
                if (x >= bx && x <= bx + .19f && y >= by - .19f && y <= by + .02f)
                    return r * 5 + c;
            }
        return -1;
    }
