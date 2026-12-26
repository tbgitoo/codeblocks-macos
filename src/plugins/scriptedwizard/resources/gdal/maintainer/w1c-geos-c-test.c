#define GEOS_USE_ONLY_R_API
#include <geos_c.h>

#include <stdio.h>

static int check_point(
    GEOSContextHandle_t ctx,
    GEOSGeometry* poly,
    const char* name,
    double x,
    double y,
    char expect_contains,
    char expect_covers,
    char expect_intersects)
{
    GEOSGeometry* pt = GEOSGeom_createPointFromXY_r(ctx, x, y);
    if (!pt)
        return 0;

    char contains = GEOSContains_r(ctx, poly, pt);
    char covers = GEOSCovers_r(ctx, poly, pt);
    char intersects = GEOSIntersects_r(ctx, poly, pt);

    printf(
        "%s (%.0f,%.0f): contains=%d covers=%d intersects=%d\n",
        name,
        x,
        y,
        contains,
        covers,
        intersects);

    GEOSGeom_destroy_r(ctx, pt);

    if (contains != expect_contains
        || covers != expect_covers
        || intersects != expect_intersects)
    {
        return 0;
    }

    return 1;
}

int main(void)
{
    GEOSContextHandle_t ctx = GEOS_init_r();

    if (!ctx)
        return 2;

    GEOSGeometry* poly = GEOSGeomFromWKT_r(
        ctx,
        "POLYGON((100 100, 300 100, 300 300, 100 300, 100 100))");

    if (!poly)
    {
        GEOS_finish_r(ctx);
        return 2;
    }

    int ok = 1;

    ok &= check_point(ctx, poly, "P1", 200.0, 200.0, 1, 1, 1);
    ok &= check_point(ctx, poly, "P2", 400.0, 200.0, 0, 0, 0);
    ok &= check_point(ctx, poly, "P3", 100.0, 200.0, 0, 1, 1);

    GEOSGeom_destroy_r(ctx, poly);
    GEOS_finish_r(ctx);

    printf("w1c-geos-c-test: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}