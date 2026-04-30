#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
 
#include <mongocxx/client.hpp>
#include <mongocxx/collection.hpp>
#include <mongocxx/database.hpp>
#include <mongocxx/instance.hpp>
#include <mongocxx/uri.hpp>
#include <bsoncxx/builder/stream/document.hpp>
#include <bsoncxx/json.hpp>
 
#include <iostream>
#include <map>
#include <vector>
#include <string>
#include <sstream>
#include <cstdlib>
#include <ctime>
#include <chrono>
 
using namespace websocketpp;
typedef server<config::asio> ws_server;
 
using bsoncxx::builder::stream::document;
using bsoncxx::builder::stream::finalize;
 
// ── Structs ──────────────────────────────────────────────────────
 
struct Player {
    connection_hdl hdl;
    int score = 0;
    std::string name;
};
 
struct Room {
    std::string code;
    std::vector<Player> players;
    int board[9][9];
    int solution[9][9];
    int current_turn = 0;
};
 
// ── Server class ─────────────────────────────────────────────────
 
class SudokuServer {
public:
    SudokuServer()
        : mongo_inst{},
          mongo_client{ create_mongo_uri() },
          db{ mongo_client["sudoku1v1"] }
    {
        srv.init_asio();
        srv.clear_access_channels(log::alevel::all);
 
        srv.set_open_handler([this](connection_hdl hdl) {
            std::cout << "[+] Client connected\n";
        });
 
        srv.set_close_handler([this](connection_hdl hdl) {
            std::cout << "[-] Client disconnected\n";
            handle_disconnect(hdl);
        });
 
        srv.set_message_handler(
            [this](connection_hdl hdl, ws_server::message_ptr msg) {
                handle_message(hdl, msg->get_payload());
            }
        );
 
        srand(time(0));
        std::cout << "[db] Connected to MongoDB at localhost:27017\n";
    }

    static mongocxx::uri create_mongo_uri() {
        const char* uri_env = std::getenv("MONGODB_URI");
        if (uri_env && *uri_env) {
            return mongocxx::uri{uri_env};
        }
        return mongocxx::uri{"mongodb://localhost:27017"};
    }
 
    void run(int port) {
        srv.listen(port);
        srv.start_accept();
        std::cout << "=============================\n";
        std::cout << " Sudoku 1v1 Server (C++ + MongoDB)\n";
        std::cout << " ws://localhost:" << port << "\n";
        std::cout << "=============================\n";
        srv.run();
    }
 
private:
    ws_server srv;
    std::map<std::string, Room> rooms;
 
    // MongoDB
    mongocxx::instance mongo_inst;
    mongocxx::client   mongo_client;
    mongocxx::database db;
 
    // ── Helpers ────────────────────────────────────────────────
 
    std::string generate_room_code() {
        std::string code;
        std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        for (int i = 0; i < 6; i++)
            code += chars[rand() % chars.size()];
        return code;
    }
 
    std::vector<std::string> split(const std::string& str, char delim) {
        std::stringstream ss(str);
        std::string item;
        std::vector<std::string> tokens;
        while (getline(ss, item, delim))
            tokens.push_back(item);
        return tokens;
    }
 
    long long now_ms() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();
    }
 
    // ── Sudoku generator ───────────────────────────────────────
 
    bool is_valid(int board[9][9], int row, int col, int num) {
        for (int i = 0; i < 9; i++) {
            if (board[row][i] == num) return false;
            if (board[i][col] == num) return false;
        }
        int br = (row / 3) * 3, bc = (col / 3) * 3;
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                if (board[br + i][bc + j] == num) return false;
        return true;
    }
 
    bool solve_board(int board[9][9]) {
        for (int r = 0; r < 9; r++) {
            for (int c = 0; c < 9; c++) {
                if (board[r][c] == 0) {
                    int nums[9] = {1,2,3,4,5,6,7,8,9};
                    for (int i = 8; i > 0; i--) std::swap(nums[i], nums[rand()%(i+1)]);
                    for (int k = 0; k < 9; k++) {
                        if (is_valid(board, r, c, nums[k])) {
                            board[r][c] = nums[k];
                            if (solve_board(board)) return true;
                            board[r][c] = 0;
                        }
                    }
                    return false;
                }
            }
        }
        return true;
    }
 
    void generate_puzzle(int board[9][9], int solution[9][9], int clues = 30) {
        for (int i = 0; i < 9; i++)
            for (int j = 0; j < 9; j++)
                board[i][j] = solution[i][j] = 0;
        solve_board(solution);
        for (int i = 0; i < 9; i++)
            for (int j = 0; j < 9; j++)
                board[i][j] = solution[i][j];
        int removed = 0, target = 81 - clues;
        while (removed < target) {
            int r = rand() % 9, c = rand() % 9;
            if (board[r][c] != 0) { board[r][c] = 0; removed++; }
        }
    }
 
    // ── MongoDB: save room ─────────────────────────────────────
 
    void db_save_room(const Room& room) {
        auto rooms_col = db["rooms"];
 
        // Build board array string
        std::string board_str, solution_str;
        for (int i = 0; i < 9; i++)
            for (int j = 0; j < 9; j++) {
                board_str    += std::to_string(room.board[i][j])    + ",";
                solution_str += std::to_string(room.solution[i][j]) + ",";
            }
 
        auto doc = document{}
            << "code"       << room.code
            << "board"      << board_str
            << "solution"   << solution_str
            << "status"     << "waiting"
            << "created_at" << now_ms()
            << finalize;
 
        rooms_col.insert_one(doc.view());
        std::cout << "[db] Room saved: " << room.code << "\n";
    }
 
    // ── MongoDB: save match result ─────────────────────────────
 
    void db_save_match(const std::string& room_code,
                       const std::string& winner,
                       int score_p1, int score_p2) {
        auto matches_col = db["matches"];
 
        auto doc = document{}
            << "room_code"  << room_code
            << "winner"     << winner
            << "score_p1"   << score_p1
            << "score_p2"   << score_p2
            << "played_at"  << now_ms()
            << finalize;
 
        matches_col.insert_one(doc.view());
        std::cout << "[db] Match saved. Winner: " << winner << "\n";
    }
 
    // ── MongoDB: update player score ───────────────────────────
 
    void db_update_score(const std::string& room_code, int p1_score, int p2_score) {
        auto rooms_col = db["rooms"];
        rooms_col.update_one(
            document{} << "code" << room_code << finalize,
            document{} << "$set"
                << bsoncxx::builder::stream::open_document
                    << "score_p1" << p1_score
                    << "score_p2" << p2_score
                << bsoncxx::builder::stream::close_document
                << finalize
        );
    }
 
    // ── MongoDB: log every move ────────────────────────────────
 
    void db_log_move(const std::string& room_code,
                     int player_index, int row, int col, int val, bool correct) {
        auto moves_col = db["moves"];
        auto doc = document{}
            << "room_code"     << room_code
            << "player_index"  << player_index
            << "row"           << row
            << "col"           << col
            << "value"         << val
            << "correct"       << correct
            << "timestamp"     << now_ms()
            << finalize;
        moves_col.insert_one(doc.view());
    }
 
    // ── Message router ─────────────────────────────────────────
 
    void handle_message(connection_hdl hdl, std::string msg) {
        std::cout << "[msg] " << msg << "\n";
        if (msg == "create")
            create_room(hdl);
        else if (msg.rfind("join:", 0) == 0)
            join_room(hdl, msg.substr(5));
        else if (msg.rfind("move:", 0) == 0)
            handle_move(hdl, msg);
        else if (msg.rfind("skip:", 0) == 0)
            handle_skip(hdl, msg.substr(5));
        else if (msg.rfind("add_time:", 0) == 0)
            handle_add_time(msg);
        else if (msg == "ping")
            srv.send(hdl, "pong", frame::opcode::text);
    }
 
    // ── Room logic ─────────────────────────────────────────────
 
    void create_room(connection_hdl hdl) {
        std::string code = generate_room_code();
        Room room;
        room.code = code;
        generate_puzzle(room.board, room.solution, 30);
        room.players.push_back({hdl, 0, "Player1"});
        rooms[code] = room;
 
        // Save to MongoDB
        db_save_room(room);
 
        srv.send(hdl, "room_created:" + code, frame::opcode::text);
        std::cout << "[room] Created: " << code << "\n";
    }
 
    void join_room(connection_hdl hdl, std::string code) {
        if (rooms.find(code) == rooms.end()) {
            srv.send(hdl, "error:room_not_found", frame::opcode::text);
            return;
        }
        if (rooms[code].players.size() >= 2) {
            srv.send(hdl, "error:room_full", frame::opcode::text);
            return;
        }
        rooms[code].players.push_back({hdl, 0, "Player2"});
        broadcast(code, "player_joined");
        std::cout << "[room] Player joined: " << code << "\n";
 
        // Update room status in MongoDB
        db["rooms"].update_one(
            document{} << "code" << code << finalize,
            document{} << "$set"
                << bsoncxx::builder::stream::open_document
                    << "status" << "playing"
                << bsoncxx::builder::stream::close_document
                << finalize
        );
 
        if (rooms[code].players.size() == 2)
            start_game(code);
    }
 
    void start_game(std::string code) {
        std::cout << "[game] Starting: " << code << "\n";
        std::string board_str = "start:";
        for (int i = 0; i < 9; i++)
            for (int j = 0; j < 9; j++)
                board_str += std::to_string(rooms[code].board[i][j]) + ",";
        broadcast(code, board_str);
        broadcast(code, "turn:0");
    }
 
    void handle_skip(connection_hdl hdl, std::string code) {
        if (rooms.find(code) == rooms.end()) return;
        Room& room = rooms[code];
        room.current_turn = 1 - room.current_turn;
        broadcast(code, "turn:" + std::to_string(room.current_turn));
    }
 
    void handle_add_time(std::string msg) {
        auto parts = split(msg.substr(9), ',');
        if (parts.size() != 2) return;
        broadcast(parts[0], "add_time:" + parts[1]);
    }
 
    // ── Move handler ───────────────────────────────────────────
 
    void handle_move(connection_hdl hdl, std::string msg) {
        std::string data = msg.substr(5);
        auto parts = split(data, ',');
        if (parts.size() != 4) return;
 
        std::string code = parts[0];
        int row   = stoi(parts[1]);
        int col   = stoi(parts[2]);
        int value = stoi(parts[3]);
 
        if (rooms.find(code) == rooms.end()) return;
        Room& room = rooms[code];
        if (row < 0 || row > 8 || col < 0 || col > 8) return;
        if (value < 1 || value > 9) return;
 
        // Find which player made the move
        int player_index = -1;
        for (int i = 0; i < (int)room.players.size(); i++) {
            if (room.players[i].hdl.lock() == hdl.lock()) {
                player_index = i;
                break;
            }
        }
        if (player_index == -1) return;
 
        bool correct = (room.solution[row][col] == value);
 
        if (room.board[row][col] == 0) {
            room.board[row][col] = value;
 
            // Update score
            if (correct)
                room.players[player_index].score += 10;
            else {
                room.players[player_index].score -= 5;
                if (room.players[player_index].score < 0)
                    room.players[player_index].score = 0;
            }
 
            // Log move to MongoDB
            db_log_move(code, player_index, row, col, value, correct);
 
            // Update scores in MongoDB
            int s0 = room.players.size() > 0 ? room.players[0].score : 0;
            int s1 = room.players.size() > 1 ? room.players[1].score : 0;
            db_update_score(code, s0, s1);
 
            // Build scores string
            std::string scores = "scores:";
            for (auto& p : room.players) scores += std::to_string(p.score) + ",";
 
            broadcast(code, "update:" + data);
            broadcast(code, scores);
 
            if (!correct) srv.send(hdl, "invalid_move", frame::opcode::text);
 
            // Switch turn to the other player after every move
            room.current_turn = 1 - room.current_turn;
            broadcast(code, "turn:" + std::to_string(room.current_turn));
 
            // Check win: all cells filled
            bool board_complete = true;
            for (int i = 0; i < 9 && board_complete; i++)
                for (int j = 0; j < 9 && board_complete; j++)
                    if (room.board[i][j] == 0) board_complete = false;
 
            if (board_complete) {
                std::string winner = room.players[player_index].name;
                broadcast(code, "game_over:winner=" + winner +
                          ",scores=" + scores);
                db_save_match(code, winner, s0, s1);
            }
 
        } else {
            srv.send(hdl, "invalid_move", frame::opcode::text);
        }
    }
 
    // ── Disconnect handler ─────────────────────────────────────
 
    void handle_disconnect(connection_hdl hdl) {
        for (auto& [code, room] : rooms) {
            for (auto& p : room.players) {
                if (p.hdl.lock() == hdl.lock()) {
                    broadcast(code, "opponent_disconnected");
                    db["rooms"].update_one(
                        document{} << "code" << code << finalize,
                        document{} << "$set"
                            << bsoncxx::builder::stream::open_document
                                << "status" << "abandoned"
                            << bsoncxx::builder::stream::close_document
                            << finalize
                    );
                    return;
                }
            }
        }
    }
 
    // ── Broadcast ──────────────────────────────────────────────
 
    void broadcast(std::string code, std::string message) {
        for (auto& p : rooms[code].players) {
            try { srv.send(p.hdl, message, frame::opcode::text); }
            catch (...) {}
        }
    }
};
 
int main() {
    SudokuServer server;
    server.run(9002);
    return 0;
}