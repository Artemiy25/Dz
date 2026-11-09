#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

enum class ShipStatus {
    Normal,
    Distress
};

class Ship {
public:

    static constexpr double kEarthRadiusKm = 6371.0;

    Ship(std::string id, std::string name, double latitude, double longitude,
         ShipStatus status = ShipStatus::Normal)
        : id_(std::move(id)), name_(std::move(name)),
          latitude_(latitude), longitude_(longitude), status_(status) {
        if (!isValidId(id_)) {
            throw std::invalid_argument("invalid ship id: '" + id_ + "'");
        }
        if (!isValidName(name_)) {
            throw std::invalid_argument("invalid ship name: '" + name_ + "'");
        }
        if (!isValidCoordinates(latitude_, longitude_)) {
            throw std::invalid_argument("invalid coordinates of ship '" + id_ + "'");
        }
    }

    const std::string& id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    double latitude() const noexcept { return latitude_; }
    double longitude() const noexcept { return longitude_; }
    ShipStatus status() const noexcept { return status_; }
    bool isInDistress() const noexcept { return status_ == ShipStatus::Distress; }

    double distanceTo(const Ship& other) const noexcept {
        const double toRad = std::acos(-1.0) / 180.0;
        const double phi1 = latitude_ * toRad;
        const double phi2 = other.latitude_ * toRad;
        const double dPhi = phi2 - phi1;
        const double dLambda = (other.longitude_ - longitude_) * toRad;
        double a = std::sin(dPhi / 2) * std::sin(dPhi / 2) +
                   std::cos(phi1) * std::cos(phi2) * std::sin(dLambda / 2) * std::sin(dLambda / 2);
        a = std::min(1.0, std::max(0.0, a));
        return 2.0 * kEarthRadiusKm * std::asin(std::sqrt(a));
    }

    bool invariant() const noexcept {
        return isValidId(id_) && isValidName(name_) && isValidCoordinates(latitude_, longitude_);
    }

    static bool isValidId(const std::string& id) noexcept {
        return !id.empty() && id.find_first_of(" \t\r\n;") == std::string::npos;
    }
    static bool isValidName(const std::string& name) noexcept {
        return name.find_first_not_of(" \t\r\n") != std::string::npos &&
               name.find(';') == std::string::npos;
    }
    static bool isValidCoordinates(double latitude, double longitude) noexcept {
        return std::isfinite(latitude) && std::isfinite(longitude) &&
               latitude >= -90.0 && latitude <= 90.0 &&
               longitude >= -180.0 && longitude <= 180.0;
    }

private:
    friend class TestAccess;

    std::string id_;
    std::string name_;
    double latitude_;
    double longitude_;
    ShipStatus status_;
};

struct ReportLine {
    Ship ship;
    double distanceKm;
};

class Storage {
public:
    virtual ~Storage() = default;
    virtual std::vector<Ship> getShips() const = 0;
};

class ShipStorage : public Storage {
public:

    void add(const Ship& ship) {
        if (!ships_.emplace(ship.id(), ship).second) {
            throw std::invalid_argument("ship '" + ship.id() + "' is already in storage");
        }
    }

    void load(std::istream& in) {
        std::string line;
        std::size_t lineNo = 0;
        while (std::getline(in, line)) {
            ++lineNo;
            const std::string text = trim(line);
            if (text.empty() || text.front() == '#') {
                continue;
            }
            try {
                add(parseLine(text));
            } catch (const std::exception& e) {
                throw std::runtime_error("line " + std::to_string(lineNo) + ": " + e.what());
            }
        }
    }

    std::vector<Ship> getShips() const override {
        std::vector<Ship> result;
        result.reserve(ships_.size());
        for (const auto& entry : ships_) {
            result.push_back(entry.second);
        }
        return result;
    }

    std::size_t size() const noexcept { return ships_.size(); }

    bool invariant() const {
        for (const auto& [key, ship] : ships_) {
            if (!ship.invariant() || key != ship.id()) {
                return false;
            }
        }
        return true;
    }

    static Ship parseLine(const std::string& line) {
        std::vector<std::string> fields;
        std::size_t begin = 0;
        while (true) {
            const std::size_t end = line.find(';', begin);
            fields.push_back(trim(line.substr(begin, end - begin)));
            if (end == std::string::npos) {
                break;
            }
            begin = end + 1;
        }
        if (fields.size() != 5) {
            throw std::invalid_argument("expected 5 fields separated by ';', got " +
                                        std::to_string(fields.size()));
        }
        ShipStatus status;
        if (fields[4] == "OK") {
            status = ShipStatus::Normal;
        } else if (fields[4] == "SOS") {
            status = ShipStatus::Distress;
        } else {
            throw std::invalid_argument("unknown status '" + fields[4] + "' (expected OK or SOS)");
        }
        return Ship(fields[0], fields[1], toNumber(fields[2]), toNumber(fields[3]), status);
    }

private:
    friend class TestAccess;

    static std::string trim(const std::string& s) {
        const std::size_t first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            return "";
        }
        const std::size_t last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }

    static double toNumber(const std::string& text) {
        std::size_t parsed = 0;
        double value = 0.0;
        try {
            value = std::stod(text, &parsed);
        } catch (const std::exception&) {
            parsed = 0;
        }
        if (parsed == 0 || parsed != text.size()) {
            throw std::invalid_argument("not a number: '" + text + "'");
        }
        return value;
    }

    std::map<std::string, Ship> ships_;
};

class Report {
public:
    virtual ~Report() = default;
    virtual std::vector<ReportLine> build() const = 0;
};

class NearestShipsReport : public Report {
public:
    static constexpr std::size_t kRescuerCount = 3;

    NearestShipsReport(const Storage& storage, std::string distressId)
        : storage_(storage), distressId_(std::move(distressId)) {}

    std::vector<ReportLine> build() const override {
        const std::vector<Ship> ships = storage_.getShips();
        const auto victim = std::find_if(ships.begin(), ships.end(),
                                         [this](const Ship& s) { return s.id() == distressId_; });
        if (victim == ships.end()) {
            throw std::out_of_range("ship '" + distressId_ + "' not found");
        }
        if (!victim->isInDistress()) {
            throw std::logic_error("ship '" + distressId_ + "' does not send SOS");
        }

        std::vector<ReportLine> lines;
        for (const Ship& s : ships) {
            if (!s.isInDistress()) {
                lines.push_back({s, victim->distanceTo(s)});
            }
        }

        std::sort(lines.begin(), lines.end(), [](const ReportLine& a, const ReportLine& b) {
            if (a.distanceKm != b.distanceKm) {
                return a.distanceKm < b.distanceKm;
            }
            return a.ship.id() < b.ship.id();
        });
        if (lines.size() > kRescuerCount) {
            lines.erase(lines.begin() + kRescuerCount, lines.end());
        }
        return lines;
    }

    void print(std::ostream& out) const {
        const auto lines = build();
        out << std::fixed << std::setprecision(2) << "SOS: [" << distressId_ << "]\n";
        if (lines.empty()) {
            out << "  No ships available to help.\n";
            return;
        }
        if (lines.size() < kRescuerCount) {
            out << "  Warning: only " << lines.size() << " ship(s) available.\n";
        }
        std::size_t rank = 1;
        for (const ReportLine& l : lines) {
            out << "  " << rank++ << ". " << l.ship.name() << " [" << l.ship.id() << "] - "
                << l.distanceKm << " km (" << l.distanceKm / 1.852 << " nmi)\n";
        }
    }

private:
    const Storage& storage_;
    std::string distressId_;
};

int run(const std::vector<std::string>& args, std::istream& in,
        std::ostream& out, std::ostream& err) {
    if (args.size() > 1) {
        err << "Usage: sos_rescue [ships_file]\n";
        return 2;
    }
    try {
        ShipStorage storage;
        if (args.empty()) {
            storage.load(in);
        } else {
            std::ifstream file(args[0]);
            if (!file) {
                err << "Error: cannot open file '" << args[0] << "'\n";
                return 1;
            }
            storage.load(file);
        }
        bool anySos = false;
        for (const Ship& s : storage.getShips()) {
            if (s.isInDistress()) {
                anySos = true;
                NearestShipsReport(storage, s.id()).print(out);
            }
        }
        if (!anySos) {
            out << "No SOS signals detected.\n";
        }
    } catch (const std::exception& e) {
        err << "Error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}

#ifndef SOS_TESTING
int main(int argc, char* argv[]) {
    return run(std::vector<std::string>(argv + 1, argv + argc), std::cin, std::cout, std::cerr);
}
#endif
