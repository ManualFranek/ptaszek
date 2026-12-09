#include <ncurses.h>
#include <chrono>
#include <random>
#include <string>
#include <thread>
#include <vector>

struct Pipe {
    float x;
    int gapY;
    bool scored;
};

enum class State { Ready, Playing, Paused, Over };

static const int   PIPE_W      = 6;
static const int   PIPE_SPACE  = 30;
static const float GRAVITY     = 0.045f;
static const float FLAP        = -0.65f;
static const float MAX_FALL    = 0.9f;
static const float PIPE_SPEED  = 0.5f;
static const int   FPS         = 30;

static void center(int row, int W, const std::string& s, int pair = 0) {
    int col = (W - (int)s.size()) / 2;
    if (col < 0) col = 0;
    if (pair) attron(COLOR_PAIR(pair) | A_BOLD);
    mvaddstr(row, col, s.c_str());
    if (pair) attroff(COLOR_PAIR(pair) | A_BOLD);
}

int main() {
    initscr();
    cbreak();
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);

    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(1, COLOR_YELLOW, -1);
        init_pair(2, COLOR_GREEN, -1);
        init_pair(3, COLOR_CYAN, -1);
        init_pair(4, COLOR_RED, -1);
        init_pair(5, COLOR_WHITE, -1);
    }

    std::mt19937 rng(std::random_device{}());

    int H, W;
    getmaxyx(stdscr, H, W);

    State state = State::Ready;
    float birdY = H / 2.0f, vel = 0.0f;
    std::vector<Pipe> pipes;
    int score = 0, best = 0;
    long frame = 0;

    auto gapSize = [&]() { return std::max(5, std::min(9, H / 3)); };

    auto reset = [&]() {
        birdY = H / 2.0f;
        vel = 0.0f;
        pipes.clear();
        score = 0;
        state = State::Ready;
    };

    auto spawnPipe = [&]() {
        int gap = gapSize();
        int lo = 2, hi = H - 2 - gap;
        if (hi < lo) hi = lo;
        std::uniform_int_distribution<int> d(lo, hi);
        pipes.push_back({(float)W, d(rng), false});
    };

    const auto frameTime = std::chrono::milliseconds(1000 / FPS);
    bool running = true;

    while (running) {
        auto start = std::chrono::steady_clock::now();
        getmaxyx(stdscr, H, W);
        int bx = W / 5;
        int gap = gapSize();

        int ch;
        while ((ch = getch()) != ERR) {
            switch (ch) {
                case 'q': case 'Q': running = false; break;
                case ' ': case 'w': case 'W': case KEY_UP:
                    if (state == State::Ready) { state = State::Playing; vel = FLAP; }
                    else if (state == State::Playing) vel = FLAP;
                    else if (state == State::Over) reset();
                    break;
                case 'p': case 'P':
                    if (state == State::Playing) state = State::Paused;
                    else if (state == State::Paused) state = State::Playing;
                    break;
                case 'r': case 'R': reset(); break;
                default: break;
            }
        }

        if (state == State::Playing) {
            vel += GRAVITY;
            if (vel > MAX_FALL) vel = MAX_FALL;
            birdY += vel;
            if (birdY < 1) { birdY = 1; vel = 0; }

            for (auto& p : pipes) p.x -= PIPE_SPEED;
            if (!pipes.empty() && pipes.front().x + PIPE_W < 0) pipes.erase(pipes.begin());
            if (pipes.empty() || pipes.back().x < W - PIPE_SPACE) spawnPipe();

            int by = (int)birdY;
            if (by >= H - 1) state = State::Over;

            for (auto& p : pipes) {
                int px = (int)p.x;
                bool overlap = (bx + 1 >= px) && (bx < px + PIPE_W);
                if (overlap && (by < p.gapY || by >= p.gapY + gap)) state = State::Over;
                if (!p.scored && px + PIPE_W <= bx) { p.scored = true; ++score; }
            }
            if (state == State::Over && score > best) best = score;
        } else if (state == State::Ready) {
            birdY = H / 2.0f + ((frame / 8) % 2 ? 0.0f : -1.0f); 
        }

        erase();

        attron(COLOR_PAIR(2) | A_BOLD);
        for (auto& p : pipes) {
            int px = (int)p.x;
            for (int y = 1; y < H - 1; ++y) {
                if (y >= p.gapY && y < p.gapY + gap) continue;
                bool cap = (y == p.gapY - 1) || (y == p.gapY + gap);
                for (int dx = 0; dx < PIPE_W; ++dx) {
                    int x = px + dx;
                    if (x < 0 || x >= W) continue;
                    char c;
                    if (cap) c = '=';
                    else c = (dx == 0 || dx == PIPE_W - 1) ? '|' : '#';
                    mvaddch(y, x, c);
                }
            }
        }
        attroff(COLOR_PAIR(2) | A_BOLD);


        attron(COLOR_PAIR(5));
        for (int x = 0; x < W; ++x)
            mvaddch(H - 1, x, ((x + frame / 2) % 4 == 0) ? '/' : '=');
        attroff(COLOR_PAIR(5));


        int by = std::max(1, std::min(H - 2, (int)birdY));
        attron(COLOR_PAIR(1) | A_BOLD);
        mvaddstr(by, bx, vel < 0 ? "(>" : "@>");
        attroff(COLOR_PAIR(1) | A_BOLD);


        attron(COLOR_PAIR(3) | A_BOLD);
        mvprintw(0, 1, "Wynik: %d   Rekord: %d", score, best);
        attroff(COLOR_PAIR(3) | A_BOLD);

        if (state == State::Ready) {
            center(H / 2 - 4, W, "FLAPPY BIRD", 1);
            center(H / 2 + 3, W, "SPACJA - start / skok", 3);
            center(H / 2 + 4, W, "P - pauza   Q - wyjscie", 3);
        } else if (state == State::Paused) {
            center(H / 2, W, "PAUZA (P aby wznowic)", 3);
        } else if (state == State::Over) {
            center(H / 2 - 1, W, "GAME OVER", 4);
            center(H / 2 + 1, W, "Wynik: " + std::to_string(score), 3);
            center(H / 2 + 2, W, "SPACJA - jeszcze raz   Q - wyjscie", 3);
        }

        refresh();
        ++frame;

        auto elapsed = std::chrono::steady_clock::now() - start;
        if (elapsed < frameTime) std::this_thread::sleep_for(frameTime - elapsed);
    }

    endwin();
    return 0;
}
