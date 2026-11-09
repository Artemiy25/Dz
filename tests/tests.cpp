#define SOS_TESTING
#include "../sos.cpp"

#include <gtest/gtest.h>

#include <limits>
#include <sstream>

class TestAccess {
public:
    static void setId(Ship& s, const std::string& id) { s.id_ = id; }
    static void setName(Ship& s, const std::string& name) { s.name_ = name; }
    static void setLatitude(Ship& s, double lat) { s.latitude_ = lat; }
    static std::map<std::string, Ship>& ships(ShipStorage& st) { return st.ships_; }
};

namespace {

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

class FakeStorage : public Storage {
public:
    std::vector<Ship> ships;
    std::vector<Ship> getShips() const override { return ships; }
};

ShipStorage makeStorage() {
    ShipStorage st;
    st.add(Ship("SOS", "Victim", 0.0, 0.0, ShipStatus::Distress));
    st.add(Ship("S5", "Fifth", 5.0, 0.0));
    st.add(Ship("S1", "First", 1.0, 0.0));
    st.add(Ship("S4", "Fourth", 0.0, -4.0));
    st.add(Ship("S2", "Second", -2.0, 0.0));
    st.add(Ship("S3", "Third", 0.0, 3.0));
    return st;
}

}

TEST(ShipTest, ConstructsAndStoresFields) {
    const Ship s("273", "Neva", 59.9, 24.5);
    EXPECT_EQ(s.id(), "273");
    EXPECT_EQ(s.name(), "Neva");
    EXPECT_DOUBLE_EQ(s.latitude(), 59.9);
    EXPECT_DOUBLE_EQ(s.longitude(), 24.5);
    EXPECT_EQ(s.status(), ShipStatus::Normal);
    EXPECT_FALSE(s.isInDistress());
    EXPECT_TRUE(s.invariant());
}

TEST(ShipTest, DistressStatus) {
    const Ship s("A", "Titanic", 41.7, -49.9, ShipStatus::Distress);
    EXPECT_TRUE(s.isInDistress());
    EXPECT_EQ(s.status(), ShipStatus::Distress);
}

TEST(ShipTest, RejectsInvalidId) {
    EXPECT_THROW(Ship("", "Neva", 0, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A 1", "Neva", 0, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A;1", "Neva", 0, 0), std::invalid_argument);
}

TEST(ShipTest, RejectsInvalidName) {
    EXPECT_THROW(Ship("A", "", 0, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A", "   ", 0, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A", "Ne;va", 0, 0), std::invalid_argument);
    EXPECT_NO_THROW(Ship("A", "Kapitan Khlebnikov", 0, 0));
}

TEST(ShipTest, CoordinateBounds) {
    EXPECT_NO_THROW(Ship("A", "N", 90, 180));
    EXPECT_NO_THROW(Ship("A", "N", -90, -180));
    EXPECT_THROW(Ship("A", "N", 90.01, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A", "N", -90.01, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A", "N", 0, 180.01), std::invalid_argument);
    EXPECT_THROW(Ship("A", "N", 0, -180.01), std::invalid_argument);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    EXPECT_THROW(Ship("A", "N", nan, 0), std::invalid_argument);
    EXPECT_THROW(Ship("A", "N", 0, inf), std::invalid_argument);
}

TEST(ShipTest, DistanceToSelfIsZero) {
    const Ship s("A", "N", 10, 20);
    EXPECT_DOUBLE_EQ(s.distanceTo(s), 0.0);
}

TEST(ShipTest, OneDegreeOfMeridian) {
    const Ship a("A", "N", 0, 0);
    const Ship b("B", "N", 1, 0);
    EXPECT_NEAR(a.distanceTo(b), 111.19, 0.01);
    EXPECT_DOUBLE_EQ(a.distanceTo(b), b.distanceTo(a));
}

TEST(ShipTest, SaintPetersburgToMoscow) {
    const Ship spb("A", "N", 59.9343, 30.3351);
    const Ship msk("B", "N", 55.7558, 37.6173);
    EXPECT_NEAR(spb.distanceTo(msk), 634.0, 3.0);
}

TEST(ShipTest, AntipodesAndAntimeridian) {
    const double pi = std::acos(-1.0);
    EXPECT_NEAR(Ship("A", "N", 0, 0).distanceTo(Ship("B", "N", 0, 180)),
                pi * Ship::kEarthRadiusKm, 1e-6);
    EXPECT_NEAR(Ship("A", "N", 0, 179.5).distanceTo(Ship("B", "N", 0, -179.5)), 111.19, 0.01);
}

TEST(ShipTest, InvariantDetectsCorruption) {
    Ship a("A", "N", 0, 0);
    TestAccess::setId(a, "");
    EXPECT_FALSE(a.invariant());
    Ship b("B", "N", 0, 0);
    TestAccess::setName(b, " ");
    EXPECT_FALSE(b.invariant());
    Ship c("C", "N", 0, 0);
    TestAccess::setLatitude(c, 100);
    EXPECT_FALSE(c.invariant());
}

TEST(ShipStorageTest, AddAndGet) {
    ShipStorage st;
    EXPECT_EQ(st.size(), 0u);
    EXPECT_TRUE(st.getShips().empty());
    st.add(Ship("B", "Beta", 1, 1));
    st.add(Ship("A", "Alpha", 2, 2));
    EXPECT_EQ(st.size(), 2u);
    const auto ships = st.getShips();
    ASSERT_EQ(ships.size(), 2u);
    EXPECT_EQ(ships[0].id(), "A");
    EXPECT_EQ(ships[1].id(), "B");
    EXPECT_TRUE(st.invariant());
}

TEST(ShipStorageTest, RejectsDuplicateId) {
    ShipStorage st;
    st.add(Ship("A", "Alpha", 1, 1));
    EXPECT_THROW(st.add(Ship("A", "Other", 2, 2)), std::invalid_argument);
    EXPECT_EQ(st.size(), 1u);
    EXPECT_TRUE(st.invariant());
}

TEST(ShipStorageTest, InvariantDetectsWrongKey) {
    ShipStorage st;
    st.add(Ship("A", "Alpha", 1, 1));
    TestAccess::ships(st).emplace("X", Ship("Y", "Mismatch", 0, 0));
    EXPECT_FALSE(st.invariant());
}

TEST(ShipStorageTest, InvariantDetectsInvalidShip) {
    ShipStorage st;
    st.add(Ship("A", "Alpha", 1, 1));
    TestAccess::setName(TestAccess::ships(st).at("A"), "");
    EXPECT_FALSE(st.invariant());
}

TEST(ShipStorageTest, ParseLine) {
    const Ship s = ShipStorage::parseLine("273; Kapitan Khlebnikov ; 59.95 ; -24.7 ;OK");
    EXPECT_EQ(s.id(), "273");
    EXPECT_EQ(s.name(), "Kapitan Khlebnikov");
    EXPECT_DOUBLE_EQ(s.latitude(), 59.95);
    EXPECT_DOUBLE_EQ(s.longitude(), -24.7);
    EXPECT_FALSE(s.isInDistress());
    EXPECT_TRUE(ShipStorage::parseLine("1;N;0;0;SOS").isInDistress());
}

TEST(ShipStorageTest, ParseLineErrors) {
    EXPECT_THROW(ShipStorage::parseLine("1;N;0;0"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine("1;N;0;0;OK;extra"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine("1;N;0;0;HELP"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine("1;N;abc;0;OK"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine("1;N;0;12x;OK"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine("1;N;;0;OK"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine("1;N;95;0;OK"), std::invalid_argument);
    EXPECT_THROW(ShipStorage::parseLine(";N;0;0;OK"), std::invalid_argument);
}

TEST(ShipStorageTest, LoadSkipsCommentsAndBlankLines) {
    std::istringstream in("# comment\n\n   \n1;A;0;0;SOS\r\n  2;B;1;0;OK\n");
    ShipStorage st;
    st.load(in);
    EXPECT_EQ(st.size(), 2u);
    EXPECT_TRUE(st.invariant());
}

TEST(ShipStorageTest, LoadReportsLineNumber) {
    std::istringstream in("1;A;0;0;OK\n# x\n2;B;bad;0;OK\n");
    ShipStorage st;
    try {
        st.load(in);
        FAIL() << "exception expected";
    } catch (const std::runtime_error& e) {
        EXPECT_TRUE(contains(e.what(), "line 3"));
    }
}

TEST(ShipStorageTest, LoadDuplicateIsError) {
    std::istringstream in("1;A;0;0;OK\n1;B;1;1;OK\n");
    ShipStorage st;
    EXPECT_THROW(st.load(in), std::runtime_error);
}

TEST(NearestShipsReportTest, ThreeNearestInAscendingOrder) {
    const ShipStorage st = makeStorage();
    const auto lines = NearestShipsReport(st, "SOS").build();
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].ship.id(), "S1");
    EXPECT_EQ(lines[1].ship.id(), "S2");
    EXPECT_EQ(lines[2].ship.id(), "S3");
    EXPECT_NEAR(lines[0].distanceKm, 111.19, 0.01);
    EXPECT_LT(lines[0].distanceKm, lines[1].distanceKm);
    EXPECT_LT(lines[1].distanceKm, lines[2].distanceKm);
}

TEST(NearestShipsReportTest, WorksThroughStorageInterface) {
    FakeStorage st;
    st.ships = {Ship("C", "C", 0, 3), Ship("V", "V", 0, 0, ShipStatus::Distress),
                Ship("A", "A", 0, 1), Ship("D", "D", 0, 4), Ship("B", "B", 0, 2)};
    const Report& report = NearestShipsReport(st, "V");
    const auto lines = report.build();
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].ship.id(), "A");
    EXPECT_EQ(lines[1].ship.id(), "B");
    EXPECT_EQ(lines[2].ship.id(), "C");
}

TEST(NearestShipsReportTest, ShipsInDistressAreNotRescuers) {
    ShipStorage st = makeStorage();
    st.add(Ship("S0", "AlsoInDistress", 0.1, 0.0, ShipStatus::Distress));
    const auto lines = NearestShipsReport(st, "SOS").build();
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].ship.id(), "S1");
}

TEST(NearestShipsReportTest, FewerThanThreeAndNone) {
    ShipStorage st;
    st.add(Ship("V", "V", 0, 0, ShipStatus::Distress));
    EXPECT_TRUE(NearestShipsReport(st, "V").build().empty());
    st.add(Ship("A", "A", 1, 1));
    EXPECT_EQ(NearestShipsReport(st, "V").build().size(), 1u);
}

TEST(NearestShipsReportTest, EqualDistancesOrderedById) {
    FakeStorage st;
    st.ships = {Ship("V", "V", 0, 0, ShipStatus::Distress), Ship("C", "C", 0, 1),
                Ship("A", "A", 0, -1), Ship("B", "B", 1, 0)};
    const auto lines = NearestShipsReport(st, "V").build();
    ASSERT_EQ(lines.size(), 3u);
    EXPECT_EQ(lines[0].ship.id(), "A");
    EXPECT_EQ(lines[1].ship.id(), "B");
    EXPECT_EQ(lines[2].ship.id(), "C");
}

TEST(NearestShipsReportTest, Errors) {
    const ShipStorage st = makeStorage();
    EXPECT_THROW(NearestShipsReport(st, "NONE").build(), std::out_of_range);
    EXPECT_THROW(NearestShipsReport(st, "S1").build(), std::logic_error);
}

TEST(NearestShipsReportTest, Print) {
    std::ostringstream out;
    NearestShipsReport(makeStorage(), "SOS").print(out);
    const std::string s = out.str();
    EXPECT_TRUE(contains(s, "SOS: [SOS]"));
    EXPECT_TRUE(contains(s, "1. First [S1]"));
    EXPECT_TRUE(contains(s, "2. Second [S2]"));
    EXPECT_TRUE(contains(s, "3. Third [S3]"));
    EXPECT_FALSE(contains(s, "Fourth"));
    EXPECT_FALSE(contains(s, "Warning"));
}

TEST(NearestShipsReportTest, PrintWarningAndNoShips) {
    ShipStorage st;
    st.add(Ship("V", "V", 0, 0, ShipStatus::Distress));
    std::ostringstream none;
    NearestShipsReport(st, "V").print(none);
    EXPECT_TRUE(contains(none.str(), "No ships available"));
    st.add(Ship("A", "A", 1, 1));
    std::ostringstream few;
    NearestShipsReport(st, "V").print(few);
    EXPECT_TRUE(contains(few.str(), "Warning: only 1"));
}

TEST(RunTest, ReadsFromStream) {
    std::istringstream in("V;Victim;0;0;SOS\nA;Alpha;1;0;OK\n");
    std::ostringstream out, err;
    EXPECT_EQ(run({}, in, out, err), 0);
    EXPECT_TRUE(contains(out.str(), "1. Alpha [A]"));
    EXPECT_TRUE(err.str().empty());
}

TEST(RunTest, ReadsSampleFile) {
    std::istringstream in;
    std::ostringstream out, err;
    EXPECT_EQ(run({std::string(TEST_DATA_DIR) + "/ships.txt"}, in, out, err), 0);
    const std::string s = out.str();
    EXPECT_TRUE(contains(s, "SOS: [273100001]"));
    EXPECT_TRUE(contains(s, "1. Neva [273100005]"));
    EXPECT_TRUE(contains(s, "2. Kapitan Khlebnikov [273100002]"));
    EXPECT_TRUE(contains(s, "3. Baltika [273100004]"));
}

TEST(RunTest, NoSos) {
    std::istringstream in("A;Alpha;1;0;OK\n");
    std::ostringstream out, err;
    EXPECT_EQ(run({}, in, out, err), 0);
    EXPECT_TRUE(contains(out.str(), "No SOS signals detected"));
}

TEST(RunTest, Errors) {
    std::istringstream in("broken\n");
    std::ostringstream out, err;
    EXPECT_EQ(run({}, in, out, err), 1);
    EXPECT_TRUE(contains(err.str(), "Error: line 1"));

    std::ostringstream err2;
    EXPECT_EQ(run({"/nonexistent/file.txt"}, in, out, err2), 1);
    EXPECT_TRUE(contains(err2.str(), "cannot open file"));

    std::ostringstream err3;
    EXPECT_EQ(run({"a", "b"}, in, out, err3), 2);
    EXPECT_TRUE(contains(err3.str(), "Usage"));
}
