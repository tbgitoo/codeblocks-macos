#include <geos/geom/Coordinate.h>
#include <geos/geom/CoordinateSequence.h>
#include <geos/geom/GeometryFactory.h>
#include <geos/geom/Polygon.h>
#include <geos/geom/Point.h>

#include <cstdio>
#include <memory>

namespace
{

using geos::geom::Coordinate;
using geos::geom::CoordinateSequence;
using geos::geom::GeometryFactory;
using geos::geom::LinearRing;
using geos::geom::Point;
using geos::geom::Polygon;

std::unique_ptr<Polygon> makeSquarePolygon(const GeometryFactory& gf)
{
    CoordinateSequence cs;
    cs.add(Coordinate(100.0, 100.0));
    cs.add(Coordinate(300.0, 100.0));
    cs.add(Coordinate(300.0, 300.0));
    cs.add(Coordinate(100.0, 300.0));
    cs.add(Coordinate(100.0, 100.0));

    std::unique_ptr<LinearRing> shell = gf.createLinearRing(cs);
    return gf.createPolygon(std::move(shell));
}

struct Expectation
{
    const char* name;
    double x;
    double y;
    bool contains;
    bool covers;
    bool intersects;
};

bool checkPoint(
    const Polygon& poly,
    const GeometryFactory& gf,
    const Expectation& ex)
{
    std::unique_ptr<Point> pt(gf.createPoint(Coordinate(ex.x, ex.y)));

    const bool c = poly.contains(pt.get());
    const bool v = poly.covers(pt.get());
    const bool i = poly.intersects(pt.get());

    std::printf(
        "%s (%.0f,%.0f): contains=%d covers=%d intersects=%d\n",
        ex.name,
        ex.x,
        ex.y,
        c ? 1 : 0,
        v ? 1 : 0,
        i ? 1 : 0);

  if (c != ex.contains || v != ex.covers || i != ex.intersects)
        return false;

    return true;
}

} // namespace

int main()
{
    const GeometryFactory& gf = *GeometryFactory::getDefaultInstance();
    std::unique_ptr<Polygon> poly = makeSquarePolygon(gf);

    const Expectation cases[] =
    {
        { "P1", 200.0, 200.0, true,  true,  true  },
        { "P2", 400.0, 200.0, false, false, false },
        { "P3", 100.0, 200.0, false, true,  true  },
    };

    bool ok = true;

    for (const Expectation& ex : cases)
    {
        if (!checkPoint(*poly, gf, ex))
            ok = false;
    }

    std::printf("w1c-geos-cpp-test: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}