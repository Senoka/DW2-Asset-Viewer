    // ---------------------------------------------------------------- extracting what is shown (inside App)
    struct Format {
        const char *key, *name, *about;
        bool model, stage, picture;
        int moves;    // 0: as it stands now; 1: with bones and one move; 2: with bones and any number of moves
        bool folder;  // several files: they get a folder of their own
    };
    static const std::vector<Format>& allFormats()
    {
        static const std::vector<Format> all{
            {"glb", "GLB", "Blender, Godot, Unreal, web pages. Everything in one file", true, true, false, 2, false},
            {"fbx", "FBX", "Unity, Unreal, Maya, 3ds Max, Roblox and most game tools", true, true, false, 2, false},
            {"blend", "BLEND", "Blender's own file, written by the Blender on this PC", true, true, false, 2, false},
            {"dae", "DAE", "Older programs, and sites that collect game models", true, true, false, 1, true},
            {"usdz", "USDZ", "iPhone, iPad and Mac; film programs", true, true, false, 1, false},
            {"smd", "SMD", "Garry's Mod, Source Filmmaker, Half-Life", true, false, false, 2, true},
            {"obj", "OBJ", "Opens almost everywhere", true, true, false, 0, true},
            {"stl", "STL", "3D printers. The shape only", true, true, false, 0, false},
            {"3mf", "3MF", "Newer 3D printers. The shape with its pictures", true, true, false, 0, false},
            {"dxf", "DXF", "Drawing programs such as AutoCAD. The shape only", true, true, false, 0, false},
            {"png", "PNG", "Keeps what is see-through; opens everywhere", true, true, true, 0, true},
            {"tga", "TGA", "For older game tools", true, true, true, 0, true},
            {"dds", "DDS", "For game and texture mods", false, false, true, 0, true},
            {"bmp", "BMP", "For very old programs. Nothing stays see-through", false, false, true, 0, true},
            {"jpg", "JPG", "Small, for sharing. Nothing stays see-through", false, false, true, 0, true}};
        return all;
    }
    static bool onlyPictures(const std::string& key) { return key == "png" || key == "tga" || key == "dds" || key == "bmp" || key == "jpg"; }
    struct Job {
        std::string format, name, problem;
        take::Scene scene;
        std::vector<take::Picture> pictures;
        fs::path stageFile, folder, made;
        bool several = false;
        uintmax_t bytes = 0;
        std::atomic<bool> stop{false}, done{false};
    };
    bool extracting = false;
    int pickedFormat = 0;
    bool haveBlender = false; // without it BLEND is not offered: everything in the list works with nothing else on the PC
    take::Moves takeMoves = take::Moves::This;
    fs::path outFolder;
    std::unique_ptr<Job> job;
    std::thread jobThread;

    std::vector<Format> formats() const
    {
        std::vector<Format> out;
        const bool inStage = page == Flying, model = !inStage && figure.info().model >= 0;
        for (const Format& f : allFormats()) if ((inStage ? f.stage : model ? f.model : f.picture) && (haveBlender || std::string(f.key) != "blend")) out.push_back(f);
        return out;
    }
    bool saving() const { return job && !job->done; }
    void finish() { if (jobThread.joinable()) jobThread.join(); }
    void openExtract() { extracting = true; pickedFormat = 0; haveBlender = !blender().empty(); if (!saving()) { finish(); job.reset(); } if (outFolder.empty()) outFolder = extractFolder(); }
    void endExtract() { if (job) job->stop = true; finish(); job.reset(); extracting = false; }

    // Gathers what is shown; the file itself is written beside, so that the window goes on.
    void extract(const Format& f)
    {
        if (saving()) return;
        finish();
        if (outFolder.empty()) outFolder = extractFolder();
        job = std::make_unique<Job>();
        job->format = f.key; job->folder = outFolder; job->several = f.folder;
        const bool pictures = onlyPictures(f.key);
        if (page == Flying) { job->name = kNames[current]; job->stageFile = folder / "stages" / (std::to_string(current + 1) + ".stage"); }
        else {
            const Thing& t = figure.info();
            job->name = take::fileName(t.name);
            if (pictures) { job->pictures = take::pictures(figure, palette); job->several &= job->pictures.size() > 1; if (t.model < 0 && palette > 0) job->name += " (colours " + std::to_string(palette + 1) + ")"; }
            else {
                take::Moves m = f.moves == 1 && takeMoves == take::Moves::All ? take::Moves::This : takeMoves;
                const bool any = figure.move >= 0;
                if (f.moves && any && m == take::Moves::All) job->name += " - all moves";
                else if (any && (!f.moves || m == take::Moves::This)) job->name += " - " + take::fileName(take::moveNames(figure, kGroups)[size_t(figure.move)]);
                job->scene = f.moves ? take::rigged(figure, m, kGroups, std::string(f.key) != "smd") : take::posed(figure);
            }
        }
        jobThread = std::thread([j = job.get()] {
            try { write(*j); }
            catch (const std::bad_alloc&) { j->problem = "There is not enough free memory."; }
            catch (const std::exception&) { j->problem = "The files could not be written."; }
            j->done = true;
        });
    }
    static void write(Job& j)
    {
        std::error_code none;
        const bool pictures = onlyPictures(j.format);
        if (!j.stageFile.empty()) {
            if (!take::stage(j.stageFile, j.name, j.scene, pictures)) { j.problem = "The stage's file could not be read."; return; }
            if (pictures) j.pictures = std::move(j.scene.pictures);
        }
        fs::create_directories(j.folder, none);
        // Nothing is ever written over: the second one gets a number.
        const std::string upper = [&] { std::string s = j.format; for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c))); return s; }();
        for (int i = 1; i < 10000; ++i) {
            const std::string number = i > 1 ? " " + std::to_string(i) : "";
            j.made = j.folder / take::named(j.several ? j.name + " " + upper + number : j.name + number + "." + j.format);
            if (!fs::exists(j.made, none)) break;
        }
        if (j.several && !fs::create_directory(j.made, none)) { j.problem = "The folder could not be made."; return; }
        const std::string name = take::plain(j.name);
        bool ok = false;
        if (pictures) {
            ok = !j.pictures.empty();
            for (const take::Picture& p : j.pictures) ok &= !p.dots.empty() && take::put(j.several ? j.made / take::named(name + "_" + take::plain("p" + p.name).substr(1) + "." + j.format) : j.made, take::picture(p, j.format));
        } else if (j.format == "glb") ok = take::put(j.made, take::Glb().write(j.scene));
        else if (j.format == "fbx") ok = take::put(j.made, take::Fbx().write(j.scene));
        else if (j.format == "usdz") ok = take::put(j.made, take::usdz(j.scene));
        else if (j.format == "stl") ok = take::put(j.made, take::stl(j.scene));
        else if (j.format == "3mf") ok = take::put(j.made, take::threeMf(j.scene));
        else if (j.format == "dxf") ok = take::put(j.made, take::dxf(j.scene));
        else if (j.format == "obj") ok = take::obj(j.scene, j.made, name);
        else if (j.format == "dae") ok = take::dae(j.scene, j.made, name);
        else if (j.format == "smd") ok = take::smd(j.scene, j.made, name);
        else if (j.format == "blend") {
            const fs::path program = blender();
            if (program.empty()) { j.problem = "BLEND needs Blender on this PC. Without it, take GLB: Blender opens that too."; return; }
            const fs::path glb = fs::temp_directory_path(none) / ("dw2 asset viewer " + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".glb");
            ok = take::put(glb, take::Glb().write(j.scene)) && blendFrom(program, glb, j.made, j.stop);
            fs::remove(glb, none);
            if (!ok) j.problem = "Blender could not make the file. GLB works without its help.";
        }
        if (!ok) {
            if (j.problem.empty()) j.problem = "The file could not be written. Is there room, and may this folder be written to?";
            if (!j.several) fs::remove(j.made, none); // (nothing half written stays)
            return;
        }
        if (!j.several) j.bytes = fs::file_size(j.made, none);
        else for (const auto& e : fs::recursive_directory_iterator(j.made, none)) if (e.is_regular_file(none)) j.bytes += e.file_size(none);
    }

    // The panel over the page. The thing behind it stands still: that is what will be saved.
    void extractPanel()
    {
        const float w = float(GetScreenWidth()), h = float(GetScreenHeight()), pw = std::min(w * 0.94f, h * 1.30f), row = h * 0.050f, size = h * 0.0255f, edge = h * 0.028f;
        const std::vector<Format> all = formats();
        const bool person = page != Flying && figure.moves.size() > 1;
        const float ph = edge * 2 + h * 0.105f + row * float(all.size()) + (person ? h * 0.062f : 0.0f) + h * 0.077f;
        const Rectangle box{(w - pw) / 2, (h - ph) / 2, pw, ph};
        DrawRectangleRec({0, 0, w, h}, Color{0, 0, 0, 110});
        DrawRectangleRec({box.x - 2, box.y - 2, pw + 4, ph + 4}, Color{120, 98, 58, 255});
        DrawRectangleRec(box, Color{24, 21, 20, 250});
        const float left = box.x + edge, wideAll = pw - edge * 2;
        float y = box.y + edge * 0.8f;
        const std::string what = page == Flying ? kNames[current] : figure.info().name;
        middle("Extract: " + what, left, y, wideAll, h * 0.040f, kGold);
        middle("Choose what kind of file it should become", left, y + h * 0.050f, wideAll, size * 0.92f, kDim);
        y += h * 0.092f;
        const auto button = [&](const std::string& label, float& x, bool on) { // a small button; true when clicked
            const Rectangle r{x, y, wide(label, size) + size * 1.1f, size * 1.65f};
            const bool hot = over(r);
            DrawRectangleRec(r, on ? Color{104, 80, 40, 255} : hot ? Color{70, 64, 56, 255} : Color{42, 38, 35, 255});
            text(label, r.x + size * 0.55f, r.y + size * 0.32f, size, on || hot ? Color{255, 240, 205, 255} : kPale);
            x += r.width + size * 0.4f;
            return hot && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        };
        int act = -1;
        pickedFormat = std::clamp(pickedFormat, 0, int(all.size()) - 1);
        walk(pickedFormat, int(all.size()), 1);
        for (size_t i = 0; i < all.size(); ++i) {
            const Rectangle r{left, y + float(i) * row, wideAll, row - 3};
            if (over(r)) { if (mouseMoved()) pickedFormat = int(i); if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) act = int(i); }
            const bool on = int(i) == pickedFormat;
            DrawRectangleRec(r, on ? Color{88, 68, 36, 255} : Color{34, 31, 29, 255});
            text(all[i].name, r.x + size * 0.6f, r.y + (r.height - size) / 2, size, on ? Color{255, 240, 205, 255} : kGold);
            const float from = r.x + size * 4.4f, room = r.x + r.width - from - size * 0.5f;
            std::string about = all[i].about;
            if (onlyPictures(all[i].key)) { if (!all[i].model) {} else if (page == Flying || figure.info().model >= 0) about = "Only the pictures painted on it. " + about; }
            else if (person) about += all[i].moves == 1 ? ". One move" : all[i].moves == 0 ? ". As it stands now" : "";
            const float s = std::min(size, size * room / std::max(1.0f, wide(about, size)));
            text(about, from, r.y + (r.height - s) / 2, s, on ? Color{235, 230, 220, 255} : kPale);
        }
        y += row * float(all.size()) + h * 0.012f;
        if (chosen()) act = pickedFormat;
        if (person) {
            float x = left;
            text("Moves:", x, y + size * 0.32f, size, kDim); x += wide("Moves:", size) + size * 0.7f;
            if (button("this one", x, takeMoves == take::Moves::This)) takeMoves = take::Moves::This;
            if (button("all " + std::to_string(figure.moves.size()), x, takeMoves == take::Moves::All)) takeMoves = take::Moves::All;
            if (button(figure.human() ? "none (arms out)" : "none", x, takeMoves == take::Moves::None)) takeMoves = take::Moves::None;
            if (IsKeyPressed(KEY_M)) takeMoves = takeMoves == take::Moves::This ? take::Moves::All : takeMoves == take::Moves::All ? take::Moves::None : take::Moves::This;
            text("(M)", x + size * 0.2f, y + size * 0.32f, size, kDim);
            y += h * 0.062f;
        }
        {
            float x = left;
            if (button("Another folder (F)", x, false) || IsKeyPressed(KEY_F)) if (mayAsk && !saving()) if (const fs::path p = chooseFolder(GetWindowHandle(), outFolder); !p.empty()) outFolder = p;
            if (button("Open the folder (O)", x, false) || IsKeyPressed(KEY_O)) {
                std::error_code none;
                if (mayAsk) { fs::create_directories(outFolder, none); showInExplorer(job && job->done && job->problem.empty() ? job->made : outFolder); }
            }
            if (button("Close (Esc)", x, false)) act = -2;
            y += h * 0.054f;
        }
        std::string line = "Files go to: " + shownFolder(outFolder);
        Color color = kDim;
        if (saving()) { line = (job->format == "blend" ? "Blender is making the file" : "Saving") + std::string(size_t(std::fmod(time * 2.5, 4.0)), '.'); color = kGold; }
        else if (job && !job->problem.empty()) { line = job->problem; color = Color{255, 140, 120, 255}; }
        else if (job) {
            const std::u8string n = job->made.filename().u8string();
            const double mb = double(job->bytes) / 1e6;
            line = "Saved in " + shownFolder(outFolder) + ":  " + std::string(n.begin(), n.end()) + "  (" + (mb < 0.1 ? TextFormat("%.0f KB", std::max(1.0, mb * 1000)) : TextFormat("%.1f MB", mb)) + ")";
            color = Color{170, 220, 150, 255};
        }
        const float s = std::max(size * 0.55f, std::min(size, size * wideAll / std::max(1.0f, wide(line, size))));
        text(line, left, y, s, color);
        if (leave() || IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_X) || act == -2) { extracting = false; return; }
        if (act >= 0) extract(all[size_t(act)]);
    }
