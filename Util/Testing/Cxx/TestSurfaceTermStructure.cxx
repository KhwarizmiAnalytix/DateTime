#include <string>

#include "common/macros.h"
#include "date/datetime.h"
#include "term_structure/surface_term_structure.h"
#include "util/logger.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, SurfaceTermStructure)
{
    START_LOG_TO_FILE(SurfaceTermStructure);

    std::vector<datetime>  x = {datetime(4531.), datetime(4631.), datetime(7531.)};
    std::vector<datetime>  y = {datetime(4531.), datetime(4631.), datetime(5131.), datetime(7531.)};
    quarisma::matrix<double> matrix_values(x.size(), y.size());
    matrix_values = 0.01;

    auto surface =
        quarisma::util::make_ptr_const<quarisma::surface_term_structure>(x, y, matrix_values);

    surface->at(datetime(4621.), datetime(4921.));

    quarisma::surface_term_structure::write_to_json("surface_term_structure.json", surface);
    auto surface_json =
        quarisma::surface_term_structure::read_from_json("surface_term_structure.json");
    EXPECT_TRUE(surface_json.get() != nullptr);

    quarisma::surface_term_structure::write_to_binary("surface_term_structure.bin", surface);
    auto surface_binary =
        quarisma::surface_term_structure::read_from_binary("surface_term_structure.bin");
    EXPECT_TRUE(surface_binary.get() != nullptr);

    END_LOG_TO_FILE(SurfaceTermStructure);
    END_TEST();
}
