#include "pch.h"
#include "CppUnitTest.h"
#include <LRFD/MBERating.h>
#include <LRFD/RatingSolver.h>
#include <cmath>
#include <limits>
#include <stdexcept>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::LRFD;

namespace LrfdUnitTests
{
   TEST_CLASS(TestRatingServices)
   {
   public:
      TEST_METHOD(ServiceIIIInventoryFactor)
      {
         // MBE 4 Table 6A.4.2.2-2: both conditions are needed.
         Assert::AreEqual(0.8, MBERating::GetServiceIIIInventoryLiveLoadFactor(false, false));
         Assert::AreEqual(0.8, MBERating::GetServiceIIIInventoryLiveLoadFactor(true, false));
         Assert::AreEqual(0.8, MBERating::GetServiceIIIInventoryLiveLoadFactor(false, true));
         Assert::AreEqual(1.0, MBERating::GetServiceIIIInventoryLiveLoadFactor(true, true));
      }

      TEST_METHOD(BoundedRatingFactor)
      {
         int evaluations = 0;
         auto passing = [&](Float64) { ++evaluations; return 1.0; };
         Assert::AreEqual(0.8, RatingSolver::Solve(passing, {}, 0.8));
         Assert::AreEqual(8, evaluations);

         // The failing sample can be above the bound while its crossing is below it.
         auto crossing = [](Float64 rf) { return 0.81 - rf; };
         Assert::AreEqual(RatingSolver::Solve(crossing), RatingSolver::Solve(crossing, {}, 0.82));
         Assert::AreEqual(0.8, RatingSolver::Solve(crossing, {}, 0.8));

         auto reversal = [](Float64 rf) { return 0.51 <= rf && rf < 0.52 ? -1.0 : 1.0; };
         Assert::AreEqual(RatingSolver::Solve(reversal, { 0.51, 0.52 }),
            RatingSolver::Solve(reversal, { 0.51, 0.52 }, 0.55));
      }

      TEST_METHOD(IteratedRatingFactor)
      {
         auto fixed = RatingSolver::Solve([](Float64 rf) { return 40.0 - 20.0 * rf; });
         Assert::AreEqual(2.0, fixed, 1e-6);
         auto variable = RatingSolver::Solve([](Float64 rf) { return 100.0 / (1.0 + 0.1 * rf) - 10.0 - 20.0 * rf; });
         Assert::AreEqual((-21.0 + std::sqrt(1161.0)) / 4.0, variable, 1e-6);
         Assert::AreEqual(0.0, RatingSolver::Solve([](Float64) { return -1.0; }));
         Assert::AreEqual((std::numeric_limits<Float64>::max)(), RatingSolver::Solve([](Float64) { return 1.0; }));
         // A force reversal can switch the tension tie between ordinary samples.
         auto reversal = RatingSolver::Solve([](Float64 rf) { return 0.51 <= rf && rf < 0.52 ? -1.0 : 1.0; }, { 0.51, 0.52 });
         Assert::AreEqual(0.51, reversal, 1e-6);
         Assert::ExpectException<std::runtime_error>([] {
            RatingSolver::Solve([](Float64) { return (std::numeric_limits<Float64>::quiet_NaN)(); });
         });
      }

      TEST_METHOD(RatingSolutionDetails)
      {
         using Status = RatingSolver::Termination;
         RatingSolver::Result details;
         int evaluations = 0;
         auto crossing = [&](Float64 rf) { ++evaluations; return 0.81 - rf; };
         auto rf = RatingSolver::Solve(crossing, {}, 1.0, &details);
         Assert::IsTrue(details.Status == Status::Converged);
         Assert::AreEqual(rf, details.RatingFactor);
         Assert::AreEqual(evaluations, details.Evaluations);
         Assert::IsTrue(details.HasBracket);
         Assert::IsTrue(details.Lower <= 0.81 && 0.81 < details.Upper);
         Assert::IsTrue(details.Upper - details.Lower <= details.Tolerance);
         Assert::IsTrue(0 < details.Iterations);
         Assert::AreEqual(RatingSolver::Solve(crossing), rf);

         Assert::AreEqual(0.8, RatingSolver::Solve(crossing, {}, 0.8, &details));
         Assert::IsTrue(details.Status == Status::GoverningBound);
         Assert::IsFalse(details.HasBracket);

         RatingSolver::Solve([](Float64) { return -1.0; }, {}, 1.0, &details);
         Assert::IsTrue(details.Status == Status::PermanentLoadFailure);
         Assert::AreEqual(1, details.Evaluations);
         Assert::IsFalse(details.HasBracket);

         RatingSolver::Solve([](Float64) { return 1.0; }, {},
            (std::numeric_limits<Float64>::max)(), &details);
         Assert::IsTrue(details.Status == Status::SearchLimit);
         Assert::AreEqual(1e6, details.Lower);
         Assert::IsFalse(details.HasBracket);

         auto reversal = [](Float64 value) { return value < 0.51 ? 1.0 : -1.0; };
         rf = RatingSolver::Solve(reversal, { 0.51 }, 1.0, &details);
         Assert::IsTrue(details.Status == Status::Converged);
         Assert::IsTrue(0 <= reversal(rf));
         Assert::IsTrue(reversal(details.Upper) < 0);

         RatingSolver::Solve(crossing, {}, 0.0, &details);
         Assert::IsTrue(details.Status == Status::GoverningBound);
         Assert::AreEqual(0, details.Evaluations);
         Assert::IsFalse(details.HasBracket);
      }

      TEST_METHOD(ReducedDemandMinimumReinforcement)
      {
         Float64 k = MBERating::GetReducedDemandMinimumReinforcementFactor(500.0, 1000.0, 1.0);
         Assert::AreEqual(1.0 / std::sqrt(1.33), k, 1e-6);
         Assert::AreEqual(k, MBERating::GetReducedDemandMinimumReinforcementFactor(-500.0, -1000.0, 1.0), 1e-6);
         Assert::AreEqual(500.0 / 550.0, MBERating::GetReducedDemandMinimumReinforcementFactor(500.0, 550.0, 1.0), 1e-6);
         Assert::AreEqual(1.0 / std::sqrt(1.33 * 0.85), MBERating::GetReducedDemandMinimumReinforcementFactor(500.0, 1000.0, 0.85), 1e-6);
         Assert::AreEqual(1.0, MBERating::GetReducedDemandMinimumReinforcementFactor(1000.0, 500.0, 1.0));
         Assert::AreEqual(0.0, MBERating::GetReducedDemandMinimumReinforcementFactor(0.0, 1000.0, 1.0));
         Assert::AreEqual(1.0, MBERating::GetReducedDemandMinimumReinforcementFactor(-500.0, 1000.0, 1.0));
         Assert::ExpectException<std::invalid_argument>([] {
            MBERating::GetReducedDemandMinimumReinforcementFactor(500.0, 1000.0, 0.0);
         });
      }
   };
}

