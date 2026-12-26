#include <algorithm>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include <gdal_priv.h>
#include <ogrsf_frmts.h>

namespace {

struct TestPoint
{
    int x;
    int y;
};

bool LookupRegions(OGRLayer* layer, int x, int y, std::vector<std::string>& outIds)
{
    outIds.clear();

    OGRPoint point(static_cast<double>(x), static_cast<double>(y));

    layer->ResetReading();

    while (OGRFeature* feature = layer->GetNextFeature())
    {
        OGRGeometry* geom = feature->GetGeometryRef();

        if (geom && geom->Intersects(&point))
        {
            const char* id = feature->GetFieldAsString("region_id");

            if (id && id[0] != '\0')
                outIds.emplace_back(id);
        }

        OGRFeature::DestroyFeature(feature);
    }

    std::sort(outIds.begin(), outIds.end());
    return true;
}

void PrintPointResult(int x, int y, const std::vector<std::string>& ids)
{
    if (ids.empty())
    {
        std::cout << "Point (" << x << ", " << y << ") -> NONE\n";
        return;
    }

    for (const std::string& id : ids)
        std::cout << "Point (" << x << ", " << y << ") -> " << id << '\n';
}

} // namespace

int main()
{
    static const TestPoint kTests[] = {
        {200, 200},
        {600, 200},
        {200, 700},
        {50, 50},
        {500, 400},
    };

    GDALAllRegister();

    const char* path = "regions.geojson";

    GDALDataset* ds = static_cast<GDALDataset*>(
        GDALOpenEx(path, GDAL_OF_VECTOR, nullptr, nullptr, nullptr));

    if (!ds)
    {
        std::cerr << "Cannot open " << path << '\n';
        return 1;
    }

    OGRLayer* layer = ds->GetLayer(0);

    if (!layer)
    {
        std::cerr << "No vector layer in " << path << '\n';
        GDALClose(ds);
        return 1;
    }

    std::vector<std::string> hits;

    for (const TestPoint& pt : kTests)
    {
        LookupRegions(layer, pt.x, pt.y, hits);
        PrintPointResult(pt.x, pt.y, hits);
    }

    GDALClose(ds);
    return 0;
}