/*================================================================*/
/*
 * Author:  Pavel Surynek, 2023 - 2024
 * Company: Prusa Research
 *
 * File:    seq_interface.hpp
 *
 * Interface of the sequential printing SMT model for Prusa Slic3r
 */
/*================================================================*/

#ifndef __SEQ_INTERFACE_HPP__
#define __SEQ_INTERFACE_HPP__


/*----------------------------------------------------------------*/

#include "libslic3r/Polygon.hpp"
#include "libslic3r/Geometry/ConvexHull.hpp"

/*----------------------------------------------------------------*/

using namespace Slic3r;


/*----------------------------------------------------------------*/

namespace Sequential
{
    class ObjectTooLargeException : public std::runtime_error { public: explicit ObjectTooLargeException(const std::string& msg) : std::runtime_error(msg) {}};


    
/*----------------------------------------------------------------*/
    
struct PrinterGeometry
{
    // must be convex; for best performance a rectangle is recommended
    Slic3r::Polygon plate;

    // at least height 0 (corresponding to nozzle) must be present in convex_heights
    std::set<coord_t> convex_heights;
    std::set<coord_t> box_heights;

    // <height, polygons at given height>, at least one polygon must be present for height 0
    std::map<coord_t, std::vector<Slic3r::Polygon> > extruder_slices;

    bool convert_Geometry2PlateBounds(Slic3r::BoundingBox &plate_bounding_box, Slic3r::Polygon &plate_bounding_polygon) const;
};

    
/*----------------------------------------------------------------*/

enum DecimationPrecision
{
    SEQ_DECIMATION_PRECISION_UNDEFINED,
    SEQ_DECIMATION_PRECISION_LOW,
    SEQ_DECIMATION_PRECISION_HIGH    
};
    

/*----------------------------------------------------------------*/    
    
struct SolverConfiguration
{
    SolverConfiguration();
    SolverConfiguration(const PrinterGeometry &printer_geometry);
    
    void set_DecimationPrecision(DecimationPrecision decimation_precision);
    void set_ObjectGroupSize(int object_group_size);

    void setup(const PrinterGeometry &printer_geometry);

    static double convert_DecimationPrecision2Tolerance(DecimationPrecision decimation_precision);

    int bounding_box_size_optimization_step;
    int minimum_bounding_box_size;
    
    Slic3r::BoundingBox plate_bounding_box;
    Slic3r::Polygon plate_bounding_polygon;
    
    int max_refines;
    
    int object_group_size;
    int fixed_object_grouping_limit;    
    int temporal_spread;

    DecimationPrecision decimation_precision;   
    std::string optimization_timeout;
    // The z3 resource limit (rlimit) of each solver call. "0" means no limit. A wall-time timeout gives
    // results that change with the machine load. For repeatable results (tests, benchmarks), set a
    // resource limit and set optimization_timeout to SEQ_NO_TIMEOUT.
    std::string optimization_rlimit;

    bool allow_object_rotations;  /* if true, then all objects are rotated around Z axis to occupy smallest possible area w.r.t sequential printing */
    bool semi_sequential_wipe_tower;  /* if true, then wipe tower is scheduled sequentially as the last object */
    int number_of_threads;  /* number of threads to be used by the sequential solver, each thread is used for a unique optimization tactic
                               (20 tactics implemented) */
};

// The value of SolverConfiguration::optimization_timeout that disables the wall-time timeout.
inline const char* const SEQ_NO_TIMEOUT = "4294967295";

// Counts of the z3 solver calls. A call that hits the timeout or the resource limit returns "unknown".
struct SolverStatistics
{
    long checks = 0;
    long sat = 0;
    long unsat = 0;
    long unknown = 0;
};

SolverStatistics get_SolverStatistics();
void reset_SolverStatistics();

    
/*----------------------------------------------------------------*/
    
struct ObjectToPrint
{
    int id = 0;
    bool glued_to_next = false; /* the next object must be scheduled right after this object */ 
    coord_t total_height = 0;
    std::vector<std::pair<coord_t, Slic3r::Polygon>> pgns_at_height;
};


struct ScheduledObject {
    ScheduledObject(int _id, coord_t _x, coord_t _y)
	: id(_id)
	, x(_x)
	, y(_y) { /* */ }

    ScheduledObject(int _id, coord_t _x, coord_t _y, double _yaw)
	: id(_id)
	, x(_x)
	, y(_y)
	, yaw(_yaw) { /* */ }
    
    int id = 0; /* >= 0 standard object, < 0 wipe tower,
                   works in combination with SolverConfiguration::semi_sequential_wipe_tower:
		   * if SolverConfiguration::semi_sequential_wipe_tower == true and there is one object denoted with id < 0, then
                     the object with id < 0 is scheduled as a wipe tower (as the last one) while all other objects are scheduled for standard (parallel) printing
		   * if SolverConfiguration::semi_sequential_wipe_tower == false and there is one object denoted with id < 0, then
                     the object with id < 0 is scheduled as a wipe tower (as the last one) while all other objects are scheduled for sequential printing, this
		     option can be used for printing objects by different colors while the number of color changes corresponds to the number of objects,
		   * otherwise all objects are scheduled for sequential printing */
    coord_t x, y;
    double yaw = 0.0;
};


struct ScheduledPlate {
    std::vector<ScheduledObject> scheduled_objects;
};


/*----------------------------------------------------------------*/
/*
  This is the recommended interface for checking sequential printability.

  Returns true if objects are sequentially printable according to their
  ordering in the input vector and the arrangement on the plate specified
  by the schedule. Printable means that the extruder never hits printed
  objects during printing. Otherwise returns false.

  Please see the corresponding example of usage (seq_test_interface.cpp)

  Note: The function always succeeds, does not throw any exception.
*/

bool check_ScheduledObjectsForSequentialPrintability(const SolverConfiguration         &solver_configuration,
						     const PrinterGeometry             &printer_geometry,
						     const std::vector<ObjectToPrint>  &objects_to_print,
						     const std::vector<ScheduledPlate> &scheduled_plates);

/*
  This is a variant of the interface for checking sequential printability.

  If not sequentially printable returns a pair of object IDs that are in conflict,
  that is, when the second object is printed the extruder will collide with the
  first object. The returned conflict is not necessarily the first collision to
  occur when printing the object according to the given input schedule.

  Note: The function always succeeds, does not throw any exception.
 */  
std::optional<std::pair<int, int> > check_ScheduledObjectsForSequentialConflict(const SolverConfiguration         &solver_configuration,
										const PrinterGeometry             &printer_geometry,
										const std::vector<ObjectToPrint>  &objects_to_print,
										const std::vector<ScheduledPlate> &scheduled_plates);

    
/*
  Finds a print order for the objects of one plate at their given positions, so that the extruder never hits
  a printed object.

  groups (optional) gives a group id for each object of scheduled_plate, in the same order. The objects of a
  group print one after the other, in their given order (for example the instances of one model object).
  Without groups, each object is a group. Of the orders that work, the function returns the first in the
  lexicographic order of the groups' places in scheduled_plate: at each step, the free group that comes
  first in the given order prints next.

  Returns the object ids in print order. Returns nothing if no order works: two objects (or groups) hit
  each other in both orders, two objects of one group hit each other in their given order, or a cycle of
  groups blocks each other. Then blocking_pair (if given) gets two of the objects.

  Note: The function does not change the positions and does not use z3.
*/
std::optional<std::vector<int> > find_ObjectOrderForSequentialPrint(const SolverConfiguration        &solver_configuration,
								    const PrinterGeometry            &printer_geometry,
								    const std::vector<ObjectToPrint> &objects_to_print,
								    const ScheduledPlate             &scheduled_plate,
								    std::pair<int, int>              *blocking_pair = nullptr,
								    const std::vector<int>           &groups = {});

    
/*----------------------------------------------------------------*/
/*
  This is the recommended interface for sequential scheduling/arranging.

  Please see the corresponding example of usage (seq_test_interface.cpp)

  Note: The function should succeed except the case when there is an
  object that does not fit on the plate and in the case when the solver
  is unable to scedule even single object on the plate. The latter case
  is detected by timeout and should not normally happen. These failures
  are reported via exceptions.

  The trans_bed_glue parameter should be set to false when scheduling
  all objects. If only objects on a separate bed are scheduled, then
  trans_bed_glue should be set to true when there is an object on the
  previous bed that is temporally glued to the first scheduled object.
  In such a case, the first object will be scheduled as first temporally.
*/

std::vector<ScheduledPlate> schedule_ObjectsForSequentialPrint(const SolverConfiguration        &solver_configuration,
							       const PrinterGeometry            &printer_geometry,
							       const std::vector<ObjectToPrint> &objects_to_print,
							       std::function<void(int)>          progress_callback = [](int progress){});

/* This is a parallel version of sequential scheduling/arranging that
   runs multiple optimization tactics in parallel and returns a schedule
   from the most successful tactic (ranked by the number of plates used).
   At most the specified number of threads is used
   (solver_configuration.number_of_threads).
*/    
std::vector<ScheduledPlate> schedule_ObjectsForSequentialPrint_viaTacticPortfolio(const SolverConfiguration        &solver_configuration,
										  const PrinterGeometry            &printer_geometry,
										  const std::vector<ObjectToPrint> &objects_to_print,
										  std::function<void(int)>          progress_callback = [](int progress){});

/* This is a parallel version of sequential scheduling/arranging that
   runs sequential scheduling in parallel for various input orderings
   of objects. At most the specified number of threads is used
   (solver_configuration.number_of_threads).

*/        
std::vector<ScheduledPlate> schedule_ObjectsForSequentialPrint_viaOrderingPortfolio(const SolverConfiguration        &solver_configuration,
										    const PrinterGeometry            &printer_geometry,
										    const std::vector<ObjectToPrint> &objects_to_print,
										    std::function<void(int)>          progress_callback = [](int progress){});

/* This is a parallel version of sequential scheduling/arranging that
   runs in parallel multiple optimization tactics and various input
   orderings of objects. At most the specified number of threads is used
   (solver_configuration.number_of_threads).
*/            
std::vector<ScheduledPlate> schedule_ObjectsForSequentialPrint_viaCombinedPortfolio(const SolverConfiguration        &solver_configuration,
										    const PrinterGeometry            &printer_geometry,
										    const std::vector<ObjectToPrint> &objects_to_print,
										    std::function<void(int)>          progress_callback = [](int progress){});
    
        
    
/*
  A greedy arrange without z3. The objects go on the plates one after the other. Each object goes to a corner of the
  region where the extruder and the gantry of the earlier objects do not reach it (no-fit regions). The function tries
  16 variants (4 orders of the objects, 4 corners) and returns the result with the fewest plates, then the most
  objects on the first plate. It takes milliseconds.

  The objects in the input order of a glued unit (glued_to_next) stay together and in order. If a unit does not fit on
  an empty plate, the function throws std::runtime_error, or with split_glued the objects of the unit go on as single
  objects. The function also throws if one object does not fit on an empty plate.

  Measured with seqarrange_bench on 89 cases (2026-11-09): 145 plates against 163 for the solver with group size 8,
  better in 20 cases and worse in 3. Each result passes check_ScheduledObjectsForSequentialConflict().
*/
std::vector<ScheduledPlate> schedule_ObjectsForSequentialPrintGreedy(const SolverConfiguration        &solver_configuration,
								     const PrinterGeometry            &printer_geometry,
								     const std::vector<ObjectToPrint> &objects_to_print,
								     bool                              split_glued = false);

    
/*----------------------------------------------------------------*/
/*
  The following interface is for more internal use.
 */


void schedule_ObjectsForSequentialPrint(const SolverConfiguration        &solver_configuration,
					const PrinterGeometry            &printer_geometry,
					const std::vector<ObjectToPrint> &objects_to_print,
					std::vector<ScheduledPlate>      &scheduled_plates,
					std::function<void(int)>          progress_callback = [](int progress){});
    
int schedule_ObjectsForSequentialPrint(const SolverConfiguration        &solver_configuration,
				       const std::vector<ObjectToPrint> &objects_to_print,
				       std::vector<ScheduledPlate>      &scheduled_plates,
				       std::function<void(int)>          progress_callback = [](int progress){});

void setup_ExtruderUnreachableZones(const SolverConfiguration                  &solver_configuration,
				    std::vector<std::vector<Slic3r::Polygon> > &convex_unreachable_zones,
				    std::vector<std::vector<Slic3r::Polygon> > &box_unreachable_zones);

int schedule_ObjectsForSequentialPrint(const SolverConfiguration                        &solver_configuration,
				       const std::vector<ObjectToPrint>                 &objects_to_print,
				       const std::vector<std::vector<Slic3r::Polygon> > &convex_unreachable_zones,
				       const std::vector<std::vector<Slic3r::Polygon> > &box_unreachable_zones,     
				       std::vector<ScheduledPlate>                      &scheduled_plates,
				       std::function<void(int)>                          progress_callback = [](int progress){});

    
/*----------------------------------------------------------------*/

} // namespace Sequential


/*----------------------------------------------------------------*/

#endif /* __SEQ_INTERFACE_HPP__ */
