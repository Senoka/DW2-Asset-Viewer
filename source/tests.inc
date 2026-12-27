// The viewer's tests, with a hidden window (see the top of viewer.cpp). Part of viewer.cpp.
void testSize(const std::vector<std::string>& args, int& width, int& height)
{
    if (args[0] == "--shot" && args.size() >= 6) { width = std::atoi(args[4].c_str()); height = std::atoi(args[5].c_str()); }
    if (args[0] == "--thumbs") { width = 960; height = 630; }
}

int runTest(App& app, const std::vector<std::string>& args)
{
    const std::string& what = args[0];
    const auto arg = [&](size_t i, const char* other) { return args.size() > i ? args[i] : std::string(other); };
    int result = 0;
    app.mayAsk = false; // (no test opens a window that waits for somebody)
    if (what == "--shot" && args.size() >= 4) {
        app.look = {args.size() > 6 && args[6] == "fog", 1.0f, args.back() == "game" ? 31.8f : 45.0f};
        if (!app.fly(std::atoi(args[2].c_str()) - 1)) return 2;
        std::istringstream views(args[3]);
        int n = 0;
        for (std::string one; !result && std::getline(views, one, '/');) { // several views: a/b/c -> file-0.png, file-1.png ...
            app.view = viewFrom(one);
            BeginDrawing(); ClearBackground(BLACK);
            drawStage(app.stage, app.shaders, app.view, app.look, 0.0, GetRenderWidth(), GetRenderHeight());
            if (args.back() == "help") app.overlay();
            if (!save(args[1] + "-" + std::to_string(n++) + ".png")) result = 3;
            EndDrawing();
        }
    } else if (what == "--speed" && args.size() >= 2) { // milliseconds a picture, at 1920 x 1080 and from above
        SetWindowSize(1920, 1080);
        const double loading = GetTime();
        if (!app.fly(std::atoi(args[1].c_str()) - 1)) return 2;
        const double loaded = GetTime() - loading;
        double begin = 0;
        for (int i = 0; i < 330; ++i) {
            if (i == 30) begin = GetTime();
            app.view.yaw += 0.01f;
            BeginDrawing(); ClearBackground(BLACK);
            drawStage(app.stage, app.shaders, app.view, app.look, i / 60.0, GetRenderWidth(), GetRenderHeight());
            if (i % 30 == 29) { unsigned char* wait = rlReadScreenPixels(1, 1); RL_FREE(wait); } // (the card has really drawn them)
            EndDrawing();
        }
        std::printf("stage %s: loaded in %.2f s, %.2f ms a picture at %dx%d\n", args[1].c_str(), loaded, (GetTime() - begin) * 1000 / 300, GetRenderWidth(), GetRenderHeight());
    } else if (what == "--page" && args.size() >= 3) {
        if (args[2] == "stages") app.page = App::Stages;
        else if (args[2] != "start") {
            if (args[2][0] == '?') { app.openList(-1); app.search = args[2].substr(1); app.refresh(); }
            else for (size_t i = 0; i < app.library.categories.size(); ++i) if (app.library.categories[i].key == args[2]) app.openList(int(i));
        }
        for (int i = 0; i < 80; ++i) app.frame();
        BeginDrawing();
        if (app.page == App::Start) app.startPage(); else if (app.page == App::Stages) app.stagesPage(); else app.listPage();
        if (!save(args[1])) result = 3;
        EndDrawing();
    } else if (what == "--sheets" && args.size() >= 2) { // every small picture there is, with its number and name
        const double begin = GetTime();
        int made = 0;
        for (size_t c = 0; c < app.library.categories.size(); ++c) {
            app.openList(int(c));
            const int columns = 8, w = 200, h = 172, n = int(app.listed.size());
            for (int first = 0, part = 0; first < n; first += columns * 7, ++part) {
                const int many = std::min(n - first, columns * 7);
                Image sheet = GenImageColor(columns * w, (many + columns - 1) / columns * h, BLACK);
                for (int i = 0; i < many; ++i) {
                    const int k = app.listed[size_t(first + i)];
                    if (!app.small.count(k)) { app.makeSmall(k); ++made; }
                    Image one = LoadImageFromTexture(app.small[k]);
                    const float x = float(i % columns * w), y = float(i / columns * h);
                    ImageDraw(&sheet, one, {0, 0, float(one.width), float(one.height)}, {x + 2, y + 2, float(w - 4), float(h - 24)}, WHITE);
                    UnloadImage(one);
                    ImageDrawTextEx(&sheet, app.font, (std::to_string(k) + " " + app.library.things[size_t(k)].name).c_str(), {x + 3, y + float(h - 20)}, 15, 0, WHITE);
                }
                ExportImage(sheet, (args[1] + "/" + app.library.categories[c].key + "-" + std::to_string(part) + ".png").c_str());
                UnloadImage(sheet);
            }
            app.fill({}, true);
        }
        std::printf("%d small pictures in %.1f s\n", made, GetTime() - begin);
    } else if (what == "--asset" && args.size() >= 3) {
        app.openList(-1);
        int which = args[2].find_first_not_of("0123456789") == std::string::npos ? std::atoi(args[2].c_str()) : -1;
        for (size_t i = 0; which < 0 && i < app.library.things.size(); ++i) if (app.library.things[i].name == args[2]) which = int(i);
        if (which < 0 || size_t(which) >= app.library.things.size()) return 2;
        app.show(which);
        for (const char k : arg(8, "")) { // what the keys would do
            if (k == 'c') app.figure.setColour(app.figure.colour + 1);
            if (k == 'v') app.figure.setStyle(app.figure.style + 1);
            if (k == 'n') app.figure.armed = false;
            if (k == 'p') { app.showPictures = true; app.loadPlain(); }
            if (k == 'h') app.help = false;
            if (k == 'g') app.ground = false;
        }
        const std::string move = arg(3, "-");
        for (size_t i = 0; i < app.figure.moves.size(); ++i)
            if (move == app.figure.moves[i]->name || (move[0] == '#' && std::atoi(move.c_str() + 1) == int(i))) { app.setMove(int(i)); break; }
        app.playing = false;
        app.figure.frame = std::atof(arg(4, "0").c_str());
        if (!app.figure.moves.empty()) app.figure.pose(float(app.figure.frame));
        if (args.size() > 5 && args[5] != "-") app.orbit.yaw = float(std::atof(args[5].c_str()));
        if (args.size() > 6 && args[6] != "-") app.orbit.pitch = float(std::atof(args[6].c_str()));
        if (args.size() > 7) app.orbit.distance /= float(std::atof(args[7].c_str()));
        for (int i = 0; i < 2; ++i) {
            BeginDrawing(); app.assetPage(0);
            if (i && !save(args[1])) result = 3;
            EndDrawing();
        }
        std::printf("%d %s, %zu moves\n", which, app.library.things[size_t(which)].name.c_str(), app.figure.moves.size());
        for (size_t i = 0; args.back() == "list" && i < app.figure.moves.size(); ++i) std::printf("#%zu %02X %s (%s)\n", i, app.figure.moves[i]->number, app.figure.moves[i]->name.c_str(), kGroups[app.figure.moves[i]->group]);
    } else if (what == "--try" && args.size() >= 2) { // the real program with pretended keys and mouse; says where it is
        enum { KeyUp = 1, KeyDown = 2, ButtonUp = 5, ButtonDown = 6, MouseAt = 7, Wheel = 8 };
        const auto run = [&](int frames) { for (int i = 0; i < frames && !app.quit; ++i) app.frame(); };
        const auto event = [&](unsigned type, int a, int b = 0) { PlayAutomationEvent(AutomationEvent{0, type, {a, b, 0, 0}}); };
        const auto key = [&](int k, int frames = 2) { event(KeyDown, k); run(frames); event(KeyUp, k); run(8); };
        const auto click = [&](float x, float y) { event(MouseAt, int(x), int(y)); run(3); event(ButtonDown, MOUSE_BUTTON_LEFT); run(3); event(ButtonUp, MOUSE_BUTTON_LEFT); run(5); };
        const auto drag = [&](int button, int dx, int dy) {
            event(MouseAt, 500, 400); run(3); event(ButtonDown, button); run(2);
            for (int i = 1; i <= 20; ++i) { event(MouseAt, 500 + dx * i / 20, 400 + dy * i / 20); run(1); }
            event(ButtonUp, button); run(3);
        };
        const auto say = [&](const char* did) {
            static const char* pages[] = {"start page", "stages", "list", "asset", "flying", "choose"};
            std::printf("%-34s %-10s ", did, pages[app.page]);
            if (app.page == App::Flying) std::printf("stage %d  x %.1f  up %.1f  z %.1f  pitch %.2f  yaw %.2f", app.current + 1, double(app.view.eye.x), double(app.view.eye.y), double(app.view.eye.z), double(app.view.pitch), double(app.view.yaw));
            if (app.page == App::List) std::printf("category %d, %zu listed, picked %d, scroll %.0f, search \"%s\"", app.listCategory, app.listed.size(), app.pickedItem, double(app.scroll), app.search.c_str());
            if (app.page == App::Asset) std::printf("%s | move %s frame %.1f %s | colour %d/%d style %d %s | yaw %.2f pitch %.2f distance %.2f target %.2f %.2f | zoom %.2f pan %.0f %.0f palette %d", app.figure.info().name.c_str(),
                app.figure.move >= 0 ? app.figure.moves[size_t(app.figure.move)]->name.c_str() : "-", app.figure.frame, app.playing ? "" : "paused", app.figure.colour + 1, app.figure.colourCount(), app.figure.style,
                app.figure.armed ? "armed" : "unarmed", double(app.orbit.yaw), double(app.orbit.pitch), double(app.orbit.distance), double(app.orbit.target.x), double(app.orbit.target.y), double(app.zoom), double(app.pan.x), double(app.pan.y), app.palette);
            std::printf("\n");
        };
        const auto shot = [&](const char* name) { if (!save(args[1] + "/" + name)) result = 3; };
        run(5); say("start page");
        key(KEY_ENTER); say("Enter: stages"); key(KEY_RIGHT); key(KEY_ENTER); say("right, Enter: Hu Lao");
        key(KEY_W, 60); say("W for a second"); drag(MOUSE_BUTTON_LEFT, 200, -100); say("mouse dragged right and up"); key(KEY_T); say("T"); key(KEY_FIVE); say("5"); key(KEY_ESCAPE); say("Esc");
        const Rectangle last = App::stageGrid().at(7);
        click(last.x + 40, last.y + 40); say("click on the last stage"); key(KEY_ESCAPE); key(KEY_ESCAPE); say("Esc, Esc");
        const Rectangle officers = app.startGrid().at(1);
        click(officers.x + 40, officers.y + 40); say("click on Officers"); run(30); shot("try-officers.png");
        const Rectangle third = App::listGrid().at(2);
        click(third.x + 40, third.y + 40); say("click on the third"); run(20); say("a moment later"); shot("try-asset.png");
        key(KEY_DOWN); key(KEY_DOWN); say("down, down"); key(KEY_SPACE); const double stood = app.figure.frame; run(10); say(app.figure.frame == stood ? "Space (stands still)" : "Space (DOES NOT STAND STILL)");
        key(KEY_SPACE); drag(MOUSE_BUTTON_LEFT, 200, 60); say("drag"); drag(MOUSE_BUTTON_RIGHT, 100, 50); say("right drag"); event(Wheel, 0, 3); run(3); say("wheel"); key(KEY_R); say("R");
        key(KEY_V); say("V"); key(KEY_V); key(KEY_P); run(3); shot("try-pictures.png"); key(KEY_ESCAPE); say("P, Esc"); key(KEY_RIGHT); say("right"); key(KEY_LEFT); key(KEY_LEFT); say("left, left");
        click(float(GetScreenWidth()) - 120, 300); say("click in the list of moves"); event(MouseAt, GetScreenWidth() - 120, 300); event(Wheel, 0, -5); run(20); shot("try-moves.png"); say("wheel over the list");
        key(KEY_ESCAPE); say("Esc"); key(KEY_ESCAPE); say("Esc");
        app.openList(2); run(5); key(KEY_ENTER); say("a soldier"); key(KEY_C); say("C"); key(KEY_V); say("V"); key(KEY_V); key(KEY_V); say("V, V"); key(KEY_V); say("V"); key(KEY_ESCAPE);
        app.openList(7); run(5); event(Wheel, 0, -10); run(40); say("walls, wheel"); key(KEY_END); run(40); say("End"); key(KEY_ENTER); say("Enter"); key(KEY_ESCAPE); run(5); say("Esc"); shot("try-walls.png"); key(KEY_ESCAPE);
        app.search = "tree"; app.listCategory = -1; app.refresh(); app.page = App::List; run(30); say("looking for a tree"); shot("try-search.png"); key(KEY_BACKSPACE); say("Backspace"); key(KEY_ESCAPE); say("Esc");
        app.openList(13); run(5); key(KEY_ENTER); say("a picture"); drag(MOUSE_BUTTON_LEFT, 50, 20); event(Wheel, 0, 2); run(3); say("drag, wheel"); shot("try-picture.png"); key(KEY_ESCAPE); key(KEY_ESCAPE); say("Esc, Esc");
        key(KEY_ESCAPE);
        std::printf("closed: %s\n", app.quit ? "yes" : "no");
        app.quit = false;
        // Every single thing opened once, with every move.
        app.openList(-1);
        size_t moves = 0, bad = 0;
        const double begin = GetTime();
        for (int i = 0; i < int(app.listed.size()); ++i) {
            app.show(i);
            if (app.page != App::Asset) { std::printf("NOT OPENED: %d\n", i); ++bad; continue; }
            for (size_t m = 0; m < app.figure.moves.size(); ++m) {
                app.figure.setMove(int(m)); ++moves;
                for (const float at : {0.0f, 0.5f, 1.0f}) {
                    app.figure.pose(float(moveFrames(app.figure.motion)) * at);
                    const Box b = app.figure.body.box;
                    if (!(b.max.y - b.min.y > 0.02f && b.max.y - b.min.y < 8 && std::fabs(b.max.x) < 60 && std::fabs(b.max.z) < 60)) { std::printf("odd shape: %s, %s at %.1f: %.2f high\n", app.figure.info().name.c_str(), app.figure.moves[m]->name.c_str(), double(at), double(b.max.y - b.min.y)); ++bad; }
                }
            }
        }
        std::printf("%zu things opened, %zu moves played, %zu odd, %.0f s\n", app.listed.size(), moves, bad, GetTime() - begin);
    } else if ((what == "--extract" || what == "--panel") && args.size() >= 3) {
        std::error_code none;
        if (const size_t dash = args[2].find('-'); args[2].find_first_not_of("0123456789-") == std::string::npos && dash != std::string::npos && what == "--extract") {
            // many things, by number: each into a folder with its number, people with the move of that number (going round)
            const int to = std::min(std::atoi(args[2].c_str() + dash + 1), int(app.library.things.size()) - 1);
            const std::string wanted = "," + arg(3, "") + ",", moves = arg(4, "this");
            app.openList(-1);
            app.takeMoves = moves == "all" ? take::Moves::All : moves == "none" ? take::Moves::None : take::Moves::This;
            int files = 0, bad = 0;
            for (int i = std::atoi(args[2].c_str()); i <= to; ++i) {
                app.show(i);
                if (!app.figure.moves.empty()) { app.setMove(i * 7 % int(app.figure.moves.size())); app.figure.frame = std::min(double(i % 20), double(std::max(1u, moveFrames(app.figure.motion)) - 1)); app.playing = false; app.figure.pose(float(app.figure.frame)); }
                app.outFolder = fs::path(args[1]) / std::to_string(i);
                app.haveBlender = !blender().empty();
                for (const App::Format& f : app.formats()) if (wanted.find("," + std::string(f.key) + ",") != std::string::npos) {
                    app.extract(f);
                    while (app.saving()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    ++files;
                    if (!app.job->problem.empty()) { ++bad; std::printf("%d %s, %s: %s\n", i, app.figure.info().name.c_str(), f.key, app.job->problem.c_str()); }
                }
                std::ofstream(app.outFolder / "frame.txt") << app.figure.frame;
            }
            std::printf("%d files or folders, %d problems\n", files, bad);
            return bad ? 4 : 0;
        }
        if (args[2].rfind("stage:", 0) == 0) { if (!app.fly(std::atoi(args[2].c_str() + 6) - 1)) return 2; }
        else {
            app.openList(-1);
            int which = args[2].find_first_not_of("0123456789") == std::string::npos ? std::atoi(args[2].c_str()) : -1;
            for (size_t i = 0; which < 0 && i < app.library.things.size(); ++i) if (app.library.things[i].name == args[2]) which = int(i);
            if (which < 0 || size_t(which) >= app.library.things.size()) return 2;
            app.show(which);
            const std::string move = arg(5, "-");
            for (size_t i = 0; i < app.figure.moves.size(); ++i) if (move == app.figure.moves[i]->name || (move[0] == '#' && std::atoi(move.c_str() + 1) == int(i))) { app.setMove(int(i)); break; }
            app.figure.frame = std::atof(arg(6, "0").c_str()); app.playing = false;
            if (!app.figure.moves.empty()) app.figure.pose(float(app.figure.frame));
        }
        const std::string moves = arg(4, "this");
        app.takeMoves = moves == "all" ? take::Moves::All : moves == "none" ? take::Moves::None : take::Moves::This;
        app.outFolder = what == "--extract" ? fs::path(args[1]) : fs::temp_directory_path(none) / "dw2 viewer panel test";
        app.openExtract();
        std::istringstream list(arg(3, ""));
        for (std::string one; std::getline(list, one, ',');) for (const App::Format& f : app.formats()) if (one == f.key) {
            const double begin = GetTime();
            app.extract(f);
            const double gathered = GetTime() - begin;
            while (app.saving()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            std::printf("%s: %s, %.2f MB, %.2f s (%.2f of it holding the window)\n", app.job->made.filename().string().c_str(), app.job->problem.empty() ? "saved" : app.job->problem.c_str(), double(app.job->bytes) / 1e6, GetTime() - begin, gathered);
            if (!app.job->problem.empty()) result = 4;
        }
        if (what == "--panel") for (int i = 0; i < 2; ++i) { BeginDrawing(); ClearBackground(BLACK); if (app.page == App::Flying) app.flying(0); else app.assetPage(0); if (i && !save(args[1])) result = 3; EndDrawing(); }
    } else if (what == "--moves" && args.size() >= 3) { // a sheet for every person: his moves of some groups (their numbers, as "45"), each at five moments
        const float yaw = float(std::atof(arg(3, "1.2").c_str())), pitch = float(std::atof(arg(4, "0.12").c_str()));
        const int from = std::atoi(arg(5, "0").c_str()), to = std::atoi(arg(6, "9999").c_str()), w = 200, h = 160;
        RenderTexture2D cell = LoadRenderTexture(w * 2, h * 2);
        app.openList(-1);
        for (int i = from; i < std::min(to, int(app.listed.size())); ++i) {
            if (app.library.things[size_t(i)].styles.empty() || app.library.things[size_t(i)].styles[0].sets.empty()) continue;
            Figure& f = app.figure;
            if (!f.open(app.library, i)) continue;
            std::vector<int> wanted;
            for (size_t m = 0; m < f.moves.size(); ++m) if (f.moves[m]->group < 10 && args[2].find(char('0' + f.moves[m]->group)) != std::string::npos) wanted.push_back(int(m));
            if (wanted.empty()) continue;
            Image sheet = GenImageColor(w * 10, (int(wanted.size()) + 1) / 2 * h, BLACK);
            for (size_t n = 0; n < wanted.size(); ++n) for (int k = 0; k < 5; ++k) {
                f.setMove(wanted[n]);
                f.pose(float(moveFrames(f.motion) - 1) * float(k) / 4);
                Orbit o; o.yaw = yaw; o.pitch = pitch; o.distance = f.rides() ? 7.5f : 5.2f; o.target = {f.root.x, f.rides() ? 1.4f : 1.0f, f.root.z};
                BeginTextureMode(cell); ClearBackground(Color{52, 48, 46, 255});
                app.drawFigure(f, o, float(w) / h, 0, 1.3f, 0, true, 0);
                EndTextureMode();
                Image one = LoadImageFromTexture(cell.texture);
                ImageFlipVertical(&one);
                const float x = float(int(n % 2) * 5 * w + k * w), y = float(int(n / 2) * h);
                ImageDraw(&sheet, one, {0, 0, float(one.width), float(one.height)}, {x + 1, y + 1, float(w - 2), float(h - 2)}, WHITE);
                UnloadImage(one);
                if (!k) ImageDrawTextEx(&sheet, app.font, f.moves[size_t(wanted[n])]->name.c_str(), {x + 4, y + 2}, 17, 0, WHITE);
            }
            ExportImage(sheet, (args[1] + "/" + std::to_string(i) + ".png").c_str());
            UnloadImage(sheet);
        }
        UnloadRenderTexture(cell);
    } else if (what == "--bones" && args.size() >= 2) { // where every person's bones are in every move, to be compared with another reader
        std::ofstream out(args[1]);
        app.openList(-1);
        for (int i = 0; i < int(app.listed.size()); ++i) {
            if (app.library.things[size_t(i)].styles.empty()) continue;
            Figure& f = app.figure;
            f.open(app.library, i);
            for (size_t m = 0; m < f.moves.size(); ++m) {
                f.setMove(int(m));
                for (const float part : {0.0f, 0.37f, 0.93f}) {
                    const float at = float(int(float(moveFrames(f.motion)) * part)) + (part > 0.5f ? 0.5f : 0.0f);
                    f.pose(at);
                    out << i << '|' << f.info().name << '|' << int(f.moves[m]->number) << '|' << int(f.moves[m]->group) << '|' << f.moves[m]->horse << '|' << at;
                    for (const size_t b : {size_t(0), size_t(5), size_t(15), size_t(33), f.at.size() - 1}) out << '|' << f.at[b].m[3][0] << ' ' << f.at[b].m[3][1] << ' ' << f.at[b].m[3][2] << ' ' << f.at[b].m[0][0] << ' ' << f.at[b].m[1][2];
                    out << '\n';
                }
            }
        }
    } else if (what == "--first" && args.size() >= 3) { // the first start, from a folder with nothing but the program; DW2_VIEWER_KEEP = a folder for its files; more discs: wrong ones, tried first
        const auto run = [&](int frames) { for (int i = 0; i < frames && !app.quit; ++i) app.frame(); };
        const auto key = [&](int k) { PlayAutomationEvent(AutomationEvent{0, 2, {k, 0, 0, 0}}); run(2); PlayAutomationEvent(AutomationEvent{0, 1, {k, 0, 0, 0}}); run(5); };
        const auto shot = [&](const char* name) { if (!save(args[1] + "/" + name)) result = 3; };
        const auto say = [&](const std::string& did) {
            std::error_code none;
            std::printf("%-26s page %d, files %s, folder %s, making %d, quit %d %s\n", did.c_str(), int(app.page), app.haveLibrary ? "open" : "none", fs::exists(app.folder, none) ? "there" : "absent", app.making, app.quit, app.trouble.c_str());
        };
        const auto wait = [&] { const double begin = GetTime(); while (!app.quit && (app.making || app.nextPicture < kStages) && GetTime() - begin < 100) run(1); return GetTime() - begin; };
        run(5); say("first start"); shot("first-1.png");
        if (std::string(args[2]) == "none") return result; // (only what it does at the start)
        for (size_t i = 3; i < args.size(); ++i) { app.beginWith(fs::path(args[i])); wait(); run(2); say(fs::path(args[i]).filename().string()); if (i == 3) shot("first-2.png"); }
        app.beginWith(fs::path(args[2])); run(20); say("begun"); shot("first-3.png"); key(KEY_ESCAPE); say("Esc: stopped");
        app.beginWith(fs::path(args[2]));
        const double took = wait();
        run(5); say("made in " + std::to_string(took).substr(0, 4) + " s"); shot("first-4.png");
        key(KEY_F2); say("F2"); shot("first-5.png"); key(KEY_ESCAPE); say("Esc"); key(KEY_F2);
        if (args.size() > 3) { app.beginWith(fs::path(args[3])); wait(); run(2); say("a wrong one afterwards"); key(KEY_ESCAPE); say("Esc"); key(KEY_F2); }
        if (args[0] == "--first" && args.size() > 3) { key(KEY_DOWN); key(KEY_ENTER); say("delete: asked"); shot("first-6.png"); key(KEY_ENTER); say("delete: again"); }
    } else if (what == "--thumbs") {
        for (int i = 0; i < kStages && !result; ++i) {
            if (!app.fly(i)) return 2;
            app.look = {false, i == 2 || i == 4 || i == 6 || i == 7 ? 1.6f : 1.0f, 36.0f}; // night stages a little brighter: small pictures of the dark show nothing
            BeginDrawing(); ClearBackground(BLACK);
            drawStage(app.stage, app.shaders, app.view, app.look, 0.0, GetRenderWidth(), GetRenderHeight());
            if (!save((app.folder / "stages" / (std::to_string(i + 1) + ".png")).string())) result = 3;
            EndDrawing();
        }
    } else result = 64;
    return result;
}
