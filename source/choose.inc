    // ---------------------------------------------------------------- choosing one's own copy of the game (inside App)
    Maker maker;
    int nextPicture = kStages;   // the small picture of a stage to make next; kStages: all are there
    bool mayAsk = true, making = false, onRemove = false, sure = false;
    std::string trouble;

    // Text in several lines, each in the middle. Returns where it ends.
    float paragraph(const std::string& t, float y, float size, float space, Color color) const
    {
        std::istringstream in(t);
        std::string line, word;
        const auto out = [&] { text(line, (float(GetScreenWidth()) - wide(line, size)) / 2, y, size, color); y += size * 1.35f; line.clear(); };
        while (in >> word) {
            if (!line.empty() && wide(line + " " + word, size) > space) out();
            line += (line.empty() ? "" : " ") + word;
        }
        if (!line.empty()) out();
        return y;
    }
    void bigButton(Rectangle r, const std::string& label, bool on) const
    {
        DrawRectangleRec({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, on ? kLine : Color{60, 54, 48, 255});
        DrawRectangleRec(r, on ? Color{58, 46, 30, 255} : Color{30, 27, 26, 255});
        middle(label, r.x + r.width * 0.04f, r.y + r.height * 0.27f, r.width * 0.92f, r.height * 0.46f, on ? Color{255, 236, 190, 255} : kPale);
    }
    // The small button on the first page that leads back here.
    Rectangle gameButtonAt() const { const float h = float(GetScreenHeight()), size = h * 0.022f, w = wide("My copy of the game (F2)", size) + size * 1.4f; return {float(GetScreenWidth()) - w - h * 0.02f, h * 0.03f, w, size * 1.8f}; }
    bool gameButton() const { return over(gameButtonAt()) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }
    void drawGameButton() const
    {
        const Rectangle r = gameButtonAt();
        const bool on = over(r);
        DrawRectangleLinesEx(r, 1, on ? kLine : Color{80, 72, 62, 255});
        text("My copy of the game (F2)", r.x + r.height * 0.39f, r.y + r.height * 0.22f, r.height / 1.8f, on ? kGold : kDim);
    }

    void beginWith(const fs::path& disc)
    {
        closeFiles(); // (the old files are written over)
        trouble.clear(); message.clear(); making = true; sure = false; page = Choose;
        maker.begin(disc, folder);
    }
    bool droppedDisc()
    {
        if (!IsFileDropped()) return false;
        const FilePathList files = LoadDroppedFiles();
        const std::string first = files.count ? files.paths[0] : "";
        UnloadDroppedFiles(files);
        if (first.empty()) return false;
        beginWith(fs::path(std::u8string(first.begin(), first.end())));
        return true;
    }
    // A small picture of a stage for its page, drawn twice as large first.
    void takeStagePicture(int i)
    {
        constexpr int w = 960, h = 630;
        Stage s;
        if (!load(s, folder / "stages" / (std::to_string(i + 1) + ".stage"))) return;
        const RenderTexture2D big = LoadRenderTexture(w * 2, h * 2);
        BeginTextureMode(big);
        ClearBackground(BLACK);
        // Night stages a little brighter: small pictures of the dark show nothing.
        drawStage(s, shaders, kStart, Look{false, i == 2 || i == 4 || i == 6 || i == 7 ? 1.6f : 1.0f, 36.0f}, 0.0, w * 2, h * 2);
        EndTextureMode();
        Image image = LoadImageFromTexture(big.texture);
        ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
        ImageFlipVertical(&image);
        ImageResize(&image, w, h);
        ExportImage(image, (folder / "stages" / (std::to_string(i + 1) + ".png")).string().c_str());
        UnloadImage(image);
        UnloadRenderTexture(big);
        unload(s);
    }
    void progress(float part, const std::string& what)
    {
        const float w = float(GetScreenWidth()), h = float(GetScreenHeight()), size = h * 0.030f;
        const Rectangle r{w * 0.2f, h * 0.50f, w * 0.6f, h * 0.035f};
        text(what, (w - wide(what, size)) / 2, h * 0.42f, size, kPale);
        DrawRectangleRec({r.x - 2, r.y - 2, r.width + 4, r.height + 4}, Color{80, 72, 62, 255});
        DrawRectangleRec(r, Color{18, 16, 16, 255});
        DrawRectangleRec({r.x, r.y, r.width * std::clamp(part, 0.0f, 1.0f), r.height}, kLine);
        paragraph("This is done only once. Esc: stop.", h * 0.57f, h * 0.022f, w * 0.8f, kDim);
    }
    void choosePage()
    {
        const float w = float(GetScreenWidth()), h = float(GetScreenHeight()), size = h * 0.026f, less = h * 0.022f;
        back();
        title("Dynasty Warriors 2: Asset Viewer", "Every model, stage and picture of the game, to look at");
        if (making) {
            if (leave()) { maker.stop(); making = false; if (keptReady(folder)) openFiles(); return; }
            progress(maker.part() * 0.9f, maker.doing());
            if (maker.working()) return;
            making = false;
            trouble = maker.fault();
            if (!trouble.empty()) { if (keptReady(folder)) openFiles(); return; } // (another copy was chosen in vain: the files from before are still there)
            nextPicture = 0;
            if (maker.left) message = std::to_string(maker.left) + " things of this copy could not be read";
            return;
        }
        if (nextPicture < kStages) {
            if (leave()) { quit = true; return; }
            progress(0.9f + 0.1f * float(nextPicture) / kStages, "Drawing small pictures of the stages");
            takeStagePicture(nextPicture++);
            if (nextPicture == kStages) { openFiles(); if (haveLibrary) page = Start; }
            return;
        }
        std::error_code none;
        const bool have = haveLibrary;
        float y = h * 0.20f;
        if (!trouble.empty()) y = paragraph(trouble, y, size, w * 0.8f, Color{255, 140, 120, 255}) + size;
        else y = paragraph(have ? "The viewer is using the files it made from your copy of the game." : "Nothing of the game is inside this program. Please choose your own copy of it:", y, size, w * 0.8f, kPale);
        y = paragraph("Dynasty Warriors 2 for the PlayStation 2, American version (SLUS-20079)", y + size * 0.3f, size, w * 0.8f, kGold);
        const float bw = std::min(w * 0.6f, h * 0.8f), bh = h * 0.085f;
        const Rectangle choose{(w - bw) / 2, std::max(y + size, h * 0.36f), bw, bh}, remove{choose.x, choose.y + bh * 1.35f, bw, bh};
        if (over(choose) && mouseMoved()) onRemove = false;
        if (over(remove) && have && mouseMoved()) onRemove = true;
        if (!have) onRemove = false;
        if (have && (pressed(KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN) || pressed(KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP))) onRemove = !onRemove;
        if (!onRemove) sure = false;
        bigButton(choose, have ? "Choose another copy" : "Choose your copy of the game", !onRemove);
        if (have) bigButton(remove, sure ? "Click again to delete them" : "Delete the files made from it", onRemove);
        y = (have ? remove.y : choose.y) + bh * 1.5f;
        y = paragraph("A disc image: the .cue file, a .bin or an .iso. Or the disc in a drive: choose SYSTEM.CNF on it. A file can also be dropped onto this window.", y, less, w * 0.72f, kDim) + less * 0.6f;
        y = paragraph("Your copy is only read, never changed, and nothing is sent anywhere. The files made from it take about 330 MB on this PC, in:", y, less, w * 0.72f, kDim);
        paragraph("%LOCALAPPDATA%\\DW2 Asset Viewer", y, less, w * 0.9f, kDim); // (not written out: it would show the person's name in screenshots)
        if (droppedDisc()) return;
        if (leave()) { if (have) page = Start; else quit = true; trouble.clear(); return; }
        const bool clicked = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        if ((clicked && over(choose)) || (chosen() && !onRemove)) {
            const fs::path disc = mayAsk ? chooseDisc(GetWindowHandle()) : fs::path();
            if (!disc.empty()) beginWith(disc);
        } else if (have && ((clicked && over(remove)) || (chosen() && onRemove))) {
            if (!sure) { sure = true; return; }
            closeFiles(); forget(folder); sure = false; onRemove = false;
        }
    }
