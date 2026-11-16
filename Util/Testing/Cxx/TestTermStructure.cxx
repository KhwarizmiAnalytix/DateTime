#include <vector>

#include "common/macros.h"
#include "common/pointer.h"
#include "date/datetime.h"
#include "term_structure/vector_term_structure.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, TermStructure)
{
    START_LOG_TO_FILE(TermStructure);
    std::vector<datetime> x(3);
    x[0] = 45321.;
    x[1] = 46521.;
    x[2] = 47621.;

    std::vector<double> y = {0.1, 0.3, 0.5};

    auto t1 = util::make_ptr_const<vector_term_structure>(x, y, term_structure_type::LEFT);

    EXPECT_EQ(t1->at(quarisma::datetime(45300)), 0.1);
    EXPECT_EQ(t1->at(quarisma::datetime(48621.)), 0.5);

    EXPECT_EQ(t1->at(x[0]), 0.1);
    EXPECT_EQ(t1->at(quarisma::datetime(46520.)), 0.1);
    EXPECT_EQ(t1->at(x[1]), 0.3);

    EXPECT_EQ(t1->at(quarisma::datetime(46560.)), 0.3);
    EXPECT_EQ(t1->at(x[2]), 0.5);

    auto t2 = util::make_ptr_const<vector_term_structure>(x, y, term_structure_type::RIGHT);

    EXPECT_EQ(t2->at(quarisma::datetime(45300)), 0.1);
    EXPECT_EQ(t2->at(quarisma::datetime(48621.)), 0.5);

    EXPECT_EQ(t2->at(x[0]), 0.3);

    EXPECT_EQ(t2->at(quarisma::datetime(46520.)), 0.3);
    EXPECT_EQ(t2->at(x[1]), 0.5);

    EXPECT_EQ(t2->at(quarisma::datetime(46560.)), 0.5);
    EXPECT_EQ(t2->at(x[2]), 0.5);

    END_LOG_TO_FILE(TermStructure);
    END_TEST();
}
