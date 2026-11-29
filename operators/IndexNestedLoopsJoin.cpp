#include "operators/IndexNestedLoopsJoin.h"

#include <cassert>
#include <utility>

namespace ops {

IndexNestedLoopsJoin::IndexNestedLoopsJoin(Operator& outer, heapfile::HeapFile& inner_file,
                                           Probe probe, Predicate predicate,
                                           InnerPredicate inner_predicate)
    : outer_(&outer), inner_file_(&inner_file), probe_(std::move(probe)),
      predicate_(std::move(predicate)), inner_predicate_(std::move(inner_predicate)) {}

// IndexNestedLoopsJoin::open — start one run: open the outer child and
// pull its first tuple; if there is one, probe the index with it and
// position at the probe result's start. This is the "for each r in R"
// initialization: one outer tuple in hand, one probe's row ids waiting.
//
// TODO(student): implement open (the lecture's index nested loops join,
// slide 15; the class comment in operators/IndexNestedLoopsJoin.h holds
// the full contract). Open the outer child, pull its first tuple into
// outer_row_, and — when a tuple came back — fill matches_ by probing
// with it (probe_(*outer_row_)) and reset position_ to 0. Set running_.
// Honor the header's contract: assert (or refuse) an already-open join
// and a closed inner file.
void IndexNestedLoopsJoin::open() {
    //Verificar que la operacion de union no esta abierta y que el archivo interno no este cerrado
    assert(!running_ && inner_file_->is_open());
    //Abro el hijo externo
    outer_->open();
    //Obtengo la primera tupla del hijo externo
    outer_row_ = outer_->next();

    if(outer_row_) {
        matches_=probe_(*outer_row_);
        position_=0;
    }
    // Debe quedar true aunque devuelva 0 matches
    running_=true;
}

// IndexNestedLoopsJoin::next — the next matching pair as one combined
// tuple: walk the current probe's row ids under the current outer tuple
// (fetch each from the inner file, apply the inner predicate to the raw
// row BEFORE combining, append the inner columns after the outer's,
// then let the join predicate decide over the combination); when the
// probe result runs dry, advance the outer tuple and probe again — one
// probe per outer tuple, the lecture's cost.
//
// TODO(student): implement next (slide 15's
//     for each r in R do
//         Iterator T = I.search(r[i])
//         for each s in T do
//             add t = <r,s>
// ; the class comment in operators/IndexNestedLoopsJoin.h holds the
// full contract, and operators/NestedLoopsJoin.cpp — provided — shows
// the sibling cursor shape). While outer_row_ is present: fetch
// matches_[position_] from inner_file_ (one find() pin, released by the
// call), skip the row when inner_predicate_ is set and rejects it,
// otherwise combine (outer columns first, inner appended) and return it
// when predicate_ is null or accepts. When matches_ run dry, pull the
// next outer tuple and probe again. Return nullopt once the outer side
// is exhausted — and keep answering nullopt afterwards.
std::optional<tuple::Tuple> IndexNestedLoopsJoin::next() {
    //Se verifican que primero sea open antes de ejecutar el next
    assert(running_ && "NestedLoopsJoin::next before open");
    //Mientras el outer row no sea nul se ejecuta
    while (outer_row_) {
        //Recorre todos los matches osea todos los elementos encontrados por el indice y si el predicated es correcto
        //Combina las columnas del outer con las del inner
        for (std::size_t i=position_;i<matches_.size();++i) {
            //Crea una tuple combined
            tuple::Tuple combined=*outer_row_;
            //Convierte los matches en tuplos
            tuple::Tuple tuple = inner_file_->find(matches_[i]);
            //Compara el inner_predicate del tuplo si es verdadero o nulo pasa a la siguiente.
            if (!inner_predicate_ || inner_predicate_(tuple)) {
                //Si se cumple la condicion anade columna por columna del tuplo del inner a el  combined
                for (std::size_t i=0;i<tuple.column_count();i++) {
                    combined.add_column(tuple.column(i));
                }
                //Evalua que el predicado sea correcto
                if ( !predicate_ || predicate_(combined)) {
                    //Actualiza el position en caso de que tenga que retornar nuevamente
                    position_+=1;
                    return combined;
                }
            }
            //Actualiza el position
            position_+=1;
        }
        // Pasa al siguiente outer_row y obtiene sus matches en caso de que no sean nulos
        outer_row_=outer_->next();
        if (outer_row_) {
            matches_=probe_(*outer_row_);
            position_=0;
        }
    }

    return std::nullopt;
}

// IndexNestedLoopsJoin::close — end the run: close the outer child and
// drop the probe state (the matches vector, the cursor, the running
// flag). Idempotent: a closed join closes as a no-op.
//
// TODO(student): implement close per the header's contract.
void IndexNestedLoopsJoin::close() {
    if (running_) {
        // se debe cerrar el outer, limpiar el outer_row, limpiar el vector de los matches reiniciar el position
        // y cambiar el estado de running a false
        outer_->close();
        outer_row_.reset();
        matches_.clear();
        position_=0;
        running_=false;
    }
}

}
