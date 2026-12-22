/*

    Sartorial Programming Interface (SPI) runtime libraries
    Copyright (C) 2012-2023 Sartorial Programming Ltd.

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301
    USA

*/

/**
****************************************************************************
* Source file: spi_replay_replay.cpp
****************************************************************************
*/

#include "spi_replay_replay.hpp"
#include "spi_replay_replay_helper.hpp"
#include "replay_dll_service_manager.hpp"

#include <spi/Replay.hpp>

SPI_REPLAY_BEGIN_NAMESPACE

/*
****************************************************************************
* Implementation of ReplayError
****************************************************************************
*/
ReplayErrorConstSP ReplayError::New(
    const std::string& error)
{
  SPI_PROFILE("spi_replay.ReplayError");
  replay_begin_function();
  try
  {

    auto _obj = Make(error);

    replay_end_function();

    return _obj;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayError", e); }
  catch (...)
  { throw replay_catch_all("ReplayError"); }
}

ReplayErrorConstSP ReplayError::Make(
    const std::string& error)
{
    return ReplayErrorConstSP(
        new ReplayError(error));
}

ReplayError::ReplayError(
    const std::string& error)
    :
    m_error(error)
{}

std::string ReplayError::error() const
{
    return m_error;
}

/*
****************************************************************************
* Implementation of ReplayObjectRef
****************************************************************************
*/
ReplayObjectRefConstSP ReplayObjectRef::New(
    int ref)
{
  SPI_PROFILE("spi_replay.ReplayObjectRef");
  replay_begin_function();
  try
  {

    auto _obj = Make(ref);

    replay_end_function();

    return _obj;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayObjectRef", e); }
  catch (...)
  { throw replay_catch_all("ReplayObjectRef"); }
}

ReplayObjectRefConstSP ReplayObjectRef::Make(
    int ref)
{
    return ReplayObjectRefConstSP(
        new ReplayObjectRef(ref));
}

ReplayObjectRef::ReplayObjectRef(
    int ref)
    :
    m_ref(ref)
{}

int ReplayObjectRef::ref() const
{
    return m_ref;
}

/*
****************************************************************************
* Implementation of ReplayMap
****************************************************************************
*/
ReplayMapConstSP ReplayMap::New(
    const spi::MapObjectSP& m)
{
  SPI_PROFILE("spi_replay.ReplayMap");
  replay_begin_function();
  try
  {

    auto _obj = Make(m);

    replay_end_function();

    return _obj;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayMap", e); }
  catch (...)
  { throw replay_catch_all("ReplayMap"); }
}

ReplayMapConstSP ReplayMap::Make(
    const spi::MapObjectSP& m)
{
    return ReplayMapConstSP(
        new ReplayMap(m));
}

ReplayMap::ReplayMap(
    const spi::MapObjectSP& m)
    :
    m_m(m)
{}

spi::Variant ReplayMap::get(
    const std::string& name) const
{
  replay_begin_function();
  SPI_PROFILE("spi_replay.ReplayMap.get");
  try
  {
    ReplayMapConstSP self(this);
    const spi::Variant& i_result = ReplayMap_Helper::get(self, name);
    clear_public_map();

    replay_end_function();

    return i_result;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayMap.get", e); }
  catch (...)
  { throw replay_catch_all("ReplayMap.get"); }
}

spi::Variant ReplayMap_Helper::get(
    const ReplayMapConstSP& in_self,
    const std::string& name)
{
    const ReplayMap* self = in_self.get();

    spi::Value v = self->map()->GetValue(name);

    if (v.getType() == spi::Value::ARRAY)
    {
        spi::IArrayConstSP array = v.getArray(true);

        size_t size = array->size();
        const std::vector<size_t>& dimensions = array->dimensions();
        spi::Value::Type arrayValueType = array->elementType();

        // no need to convert certain types of homogeneous arrays
        switch (arrayValueType)
        {
        case spi::Value::CHAR:
        case spi::Value::SHORT_STRING:
        case spi::Value::STRING:
        case spi::Value::BYTES:
        case spi::Value::INT:
        case spi::Value::DOUBLE:
        case spi::Value::BOOL:
        case spi::Value::DATE:
        case spi::Value::DATETIME:
            return v;
        default:
            break;
        }

        std::vector<spi::Value> values;
        values.reserve(size);

        for (size_t i = 0; i < size; ++i)
        {
            const spi::Value v_i = array->getItem(i);
            values.push_back(ReplayMap::convert_scalar_value(v_i));
        }

        spi::IArrayConstSP v_array(new spi::ValueArray(values, dimensions));

        return spi::Value(v_array);
    }
    else
    {
        return ReplayMap::convert_scalar_value(v);
    }
}

ValueType ReplayMap::getType(
    const std::string& name) const
{
  replay_begin_function();
  SPI_PROFILE("spi_replay.ReplayMap.getType");
  try
  {
    ReplayMapConstSP self(this);
    SPI_NAMESPACE::Value::Type i_result = ReplayMap_Helper::getType(self, name);
    ValueType o_result = ValueType_convert_out(i_result);
    clear_public_map();

    replay_end_function();

    return o_result;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayMap.getType", e); }
  catch (...)
  { throw replay_catch_all("ReplayMap.getType"); }
}

SPI_NAMESPACE::Value::Type ReplayMap_Helper::getType(
    const ReplayMapConstSP& in_self,
    const std::string& name)
{
    const ReplayMap* self = in_self.get();

    spi::Value v = self->map()->GetValue(name);
    return v.getType();
}

spi::MapObjectSP ReplayMap::m() const
{
    return m_m;
}

std::string ReplayMap::className() const
{
    return map()->ClassName();
}

std::vector<std::string> ReplayMap::fieldNames() const
{
    return map()->FieldNames();
}

int ReplayMap::ref() const
{
    return map()->GetRef();
}

/*
****************************************************************************
* Implementation of ReplayAction
****************************************************************************
*/

ReplayAction::inner_type ReplayAction::get_inner() const
{
    return inner_value;
}

ReplayAction::inner_type ReplayAction::get_inner(const ReplayAction::outer_type& o)
{
    if (!o)
        return inner_type();
    return o->get_inner();
}

void ReplayAction::set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayAction const >& self)
{
    SPI_PRE_CONDITION(!inner_value);
    inner_value = self;
}

ReplayAction::ReplayAction()
{}

ReplayAction::~ReplayAction()
{}

ReplayActionConstSP ReplayAction::Wrap(const inner_type& inner)
{
    if (!inner)
        return ReplayActionConstSP();
    for (size_t i = 0; i < g_sub_class_wrappers.size(); ++i)
    {
        ReplayActionConstSP o = g_sub_class_wrappers[i](inner);
        if (o)
            return o;
    }
    throw spi::RuntimeError("%s: Failed!", __FUNCTION__);
}

/*
****************************************************************************
* Implementation of ReplayFunctionAction
****************************************************************************
*/
ReplayFunctionActionConstSP ReplayFunctionAction::New(
    const ReplayMapConstSP& inputs,
    const ReplayMapConstSP& output,
    const std::string& comment)
{
  SPI_PROFILE("spi_replay.ReplayFunctionAction");
  replay_begin_function();
  try
  {
    ReplayFunctionActionConstSP _obj = Make(inputs, output, comment);

    replay_end_function();

    return _obj;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayFunctionAction", e); }
  catch (...)
  { throw replay_catch_all("ReplayFunctionAction"); }
}

ReplayFunctionActionConstSP ReplayFunctionAction::Make(
    const ReplayMapConstSP& inputs,
    const ReplayMapConstSP& output,
    const std::string& comment)
{
  try
  {
    inner_type self = make_inner(inputs, output, comment);
    return Wrap(self);
  }
  catch (std::exception& e)
  { SPI_THROW_RUNTIME_ERROR("Could not create ReplayFunctionAction object:\n" << e.what()); }
  catch (...)
  { SPI_THROW_RUNTIME_ERROR("Could not create ReplayFunctionAction object:\n" << "Unknown exception"); }
}

ReplayFunctionAction::inner_type ReplayFunctionAction::make_inner(
    const ReplayMapConstSP& o_inputs,
    const ReplayMapConstSP& o_output,
    const std::string& o_comment)
{

    const ReplayMapConstSP& inputs = o_inputs;
    const ReplayMapConstSP& output = o_output;
    const std::string& comment = o_comment;

    return ReplayFunctionAction::inner_type(new SPI_NAMESPACE::ReplayFunctionAction(
        inputs->map(),
        output->map(),
        comment));
}

ReplayFunctionAction::inner_type ReplayFunctionAction::get_inner() const
{
    return inner_value;
}

ReplayFunctionAction::inner_type ReplayFunctionAction::get_inner(const ReplayFunctionAction::outer_type& o)
{
    if (!o)
        return inner_type();
    return o->get_inner();
}

void ReplayFunctionAction::set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayFunctionAction const >& self)
{
    SPI_PRE_CONDITION(!inner_value);
    inner_value = self;
    ReplayAction::set_inner(self);
}

ReplayFunctionAction::~ReplayFunctionAction()
{}

ReplayActionConstSP ReplayFunctionAction::BaseWrap(const ReplayAction::inner_type& baseInner)
{
    inner_type inner = spi_boost::dynamic_pointer_cast< SPI_NAMESPACE::ReplayFunctionAction const >(baseInner);
    if (!inner)
        return ReplayActionConstSP();
    return Wrap(inner);
}

ReplayFunctionActionConstSP ReplayFunctionAction::Wrap(const inner_type& inner)
{
    if (!inner)
        return ReplayFunctionActionConstSP();
    return ReplayFunctionActionConstSP(new ReplayFunctionAction(inner));
}

ReplayFunctionAction::ReplayFunctionAction(const inner_type& inner)
{
    set_inner(inner);
}

ReplayMapConstSP ReplayFunctionAction::inputs() const
{
    inner_type self = get_inner();

    return ReplayMap::MakeFromMap(self->inputs());
}

ReplayMapConstSP ReplayFunctionAction::output() const
{
    inner_type self = get_inner();

    return ReplayMap::MakeFromMap(self->output());
}

std::string ReplayFunctionAction::comment() const
{
    inner_type self = get_inner();

    return self->comment();
}

/*
****************************************************************************
* Implementation of ReplayObjectAction
****************************************************************************
*/
ReplayObjectActionConstSP ReplayObjectAction::New(
    const ReplayMapConstSP& inputs)
{
  SPI_PROFILE("spi_replay.ReplayObjectAction");
  replay_begin_function();
  try
  {
    ReplayObjectActionConstSP _obj = Make(inputs);

    replay_end_function();

    return _obj;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayObjectAction", e); }
  catch (...)
  { throw replay_catch_all("ReplayObjectAction"); }
}

ReplayObjectActionConstSP ReplayObjectAction::Make(
    const ReplayMapConstSP& inputs)
{
  try
  {
    inner_type self = make_inner(inputs);
    return Wrap(self);
  }
  catch (std::exception& e)
  { SPI_THROW_RUNTIME_ERROR("Could not create ReplayObjectAction object:\n" << e.what()); }
  catch (...)
  { SPI_THROW_RUNTIME_ERROR("Could not create ReplayObjectAction object:\n" << "Unknown exception"); }
}

ReplayObjectAction::inner_type ReplayObjectAction::make_inner(
    const ReplayMapConstSP& o_inputs)
{

    const ReplayMapConstSP& inputs = o_inputs;

    return ReplayObjectAction::inner_type(new SPI_NAMESPACE::ReplayObjectAction(
        inputs->map()));
}

ReplayObjectAction::inner_type ReplayObjectAction::get_inner() const
{
    return inner_value;
}

ReplayObjectAction::inner_type ReplayObjectAction::get_inner(const ReplayObjectAction::outer_type& o)
{
    if (!o)
        return inner_type();
    return o->get_inner();
}

void ReplayObjectAction::set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayObjectAction const >& self)
{
    SPI_PRE_CONDITION(!inner_value);
    inner_value = self;
    ReplayAction::set_inner(self);
}

ReplayObjectAction::~ReplayObjectAction()
{}

ReplayActionConstSP ReplayObjectAction::BaseWrap(const ReplayAction::inner_type& baseInner)
{
    inner_type inner = spi_boost::dynamic_pointer_cast< SPI_NAMESPACE::ReplayObjectAction const >(baseInner);
    if (!inner)
        return ReplayActionConstSP();
    return Wrap(inner);
}

ReplayObjectActionConstSP ReplayObjectAction::Wrap(const inner_type& inner)
{
    if (!inner)
        return ReplayObjectActionConstSP();
    return ReplayObjectActionConstSP(new ReplayObjectAction(inner));
}

ReplayObjectAction::ReplayObjectAction(const inner_type& inner)
{
    set_inner(inner);
}

ReplayMapConstSP ReplayObjectAction::inputs() const
{
    inner_type self = get_inner();

    return ReplayMap::MakeFromMap(self->inputs());
}

/*
****************************************************************************
* Implementation of ReplayCodeGenerator
****************************************************************************
*/

ReplayCodeGenerator::inner_type ReplayCodeGenerator::get_inner() const
{
    if (!inner_value)
        return get_delegate();
    return inner_value;
}

ReplayCodeGenerator::inner_type ReplayCodeGenerator::get_inner(const ReplayCodeGenerator::outer_type& o)
{
    if (!o)
        return inner_type();
    return o->get_inner();
}

void ReplayCodeGenerator::set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator >& self)
{
    SPI_PRE_CONDITION(!inner_value);
    inner_value = self;
}

ReplayCodeGenerator::ReplayCodeGenerator()
{}

ReplayCodeGenerator::~ReplayCodeGenerator()
{}

ReplayCodeGeneratorConstSP ReplayCodeGenerator::Wrap(const inner_type& inner)
{
    if (!inner)
        return ReplayCodeGeneratorConstSP();
    for (size_t i = 0; i < g_sub_class_wrappers.size(); ++i)
    {
        ReplayCodeGeneratorConstSP o = g_sub_class_wrappers[i](inner);
        if (o)
            return o;
    }
    throw spi::RuntimeError("%s: Failed!", __FUNCTION__);
}

void ReplayCodeGenerator::GenerateFunction(
    const ReplayFunctionActionConstSP& action) const
{
  replay_begin_function();
  SPI_PROFILE("spi_replay.ReplayCodeGenerator.GenerateFunction");
  try
  {
    ReplayCodeGeneratorConstSP self(this);
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator > i_self;
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayFunctionAction const > i_action;

    SPI_PRE_CONDITION(self);
    i_self = ReplayCodeGenerator::get_inner(self);
    SPI_PRE_CONDITION(action);
    i_action = ReplayFunctionAction::get_inner(action);
    ReplayCodeGenerator_Helper::GenerateFunction(i_self, i_action);
    clear_public_map();

    replay_end_function();
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayCodeGenerator.GenerateFunction", e); }
  catch (...)
  { throw replay_catch_all("ReplayCodeGenerator.GenerateFunction"); }
}

void ReplayCodeGenerator_Helper::GenerateFunction(
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator >& self,
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayFunctionAction const >& action)
{
    self->GenerateFunction(action);
}

void ReplayCodeGenerator::GenerateObject(
    const ReplayObjectActionConstSP& action) const
{
  replay_begin_function();
  SPI_PROFILE("spi_replay.ReplayCodeGenerator.GenerateObject");
  try
  {
    ReplayCodeGeneratorConstSP self(this);
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator > i_self;
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayObjectAction const > i_action;

    SPI_PRE_CONDITION(self);
    i_self = ReplayCodeGenerator::get_inner(self);
    SPI_PRE_CONDITION(action);
    i_action = ReplayObjectAction::get_inner(action);
    ReplayCodeGenerator_Helper::GenerateObject(i_self, i_action);
    clear_public_map();

    replay_end_function();
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayCodeGenerator.GenerateObject", e); }
  catch (...)
  { throw replay_catch_all("ReplayCodeGenerator.GenerateObject"); }
}

void ReplayCodeGenerator_Helper::GenerateObject(
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator >& self,
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayObjectAction const >& action)
{
    self->GenerateObject(action);
}

class ReplayCodeGenerator_Delegate : public SPI_NAMESPACE::ReplayCodeGenerator
{
public:
    // constructor from outer class
    ReplayCodeGenerator_Delegate(const spi_replay::ReplayCodeGeneratorConstSP& self)
        : self(self)
    {}

    void GenerateFunction ( const SPI_NAMESPACE :: ReplayFunctionActionConstSP & action )
    {
        self->GenerateFunction(ReplayFunctionAction::Wrap(action));
    }

    void GenerateObject ( const SPI_NAMESPACE :: ReplayObjectActionConstSP & action )
    {
        self->GenerateObject(ReplayObjectAction::Wrap(action));
    }

private:
    // shared pointer to outer class
    spi_replay::ReplayCodeGeneratorConstSP self;
};

ReplayCodeGenerator::inner_type ReplayCodeGenerator::get_delegate() const
{
    return inner_type(new ReplayCodeGenerator_Delegate(outer_type(this)));
}

/*
****************************************************************************
* Implementation of ReplayLog
****************************************************************************
*/
ReplayLogConstSP ReplayLog::Make(
    const std::vector<spi::MapObjectSP>& items,
    const std::vector<std::string>& comments,
    const std::vector<std::string>& serviceNames)
{
  try
  {
    inner_type self = make_inner(items, comments, serviceNames);
    return Wrap(self);
  }
  catch (std::exception& e)
  { SPI_THROW_RUNTIME_ERROR("Could not create ReplayLog object:\n" << e.what()); }
  catch (...)
  { SPI_THROW_RUNTIME_ERROR("Could not create ReplayLog object:\n" << "Unknown exception"); }
}

ReplayLog::inner_type ReplayLog::make_inner(
    const std::vector<spi::MapObjectSP>& items,
    const std::vector<std::string>& comments,
    const std::vector<std::string>& serviceNames)
{
    std::vector<spi::MapConstSP> i_items;

    for (size_t i_ = 0; i_ < items.size(); ++i_)
        i_items.push_back(spi::MapObject::get_inner(items[i_]));
    ReplayLog::inner_type self (new SPI_NAMESPACE::ReplayLog(i_items, comments,
        serviceNames));
    return self;
}

ReplayLog::inner_type ReplayLog::get_inner() const
{
    return inner_value;
}

ReplayLog::inner_type ReplayLog::get_inner(const ReplayLog::outer_type& o)
{
    if (!o)
        return inner_type();
    return o->get_inner();
}

void ReplayLog::set_inner(const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog >& self)
{
    SPI_PRE_CONDITION(!inner_value);
    inner_value = self;
}

ReplayLog::~ReplayLog()
{}

ReplayLogConstSP ReplayLog::Wrap(const inner_type& inner)
{
    if (!inner)
        return ReplayLogConstSP();
    return ReplayLogConstSP(new ReplayLog(inner));
}

ReplayLog::ReplayLog(const inner_type& inner)
{
    set_inner(inner);
}

void ReplayLog::generateCode(
    const ReplayCodeGeneratorConstSP& generator) const
{
  replay_begin_function();
  SPI_PROFILE("spi_replay.ReplayLog.generateCode");
  try
  {
    ReplayLogConstSP self(this);
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog > i_self;
    spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator > i_generator;

    SPI_PRE_CONDITION(self);
    i_self = ReplayLog::get_inner(self);
    SPI_PRE_CONDITION(generator);
    i_generator = ReplayCodeGenerator::get_inner(generator);
    ReplayLog_Helper::generateCode(i_self, i_generator);
    clear_public_map();

    replay_end_function();
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayLog.generateCode", e); }
  catch (...)
  { throw replay_catch_all("ReplayLog.generateCode"); }
}

void ReplayLog_Helper::generateCode(
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog >& self,
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayCodeGenerator >& generator)
{

    self->generateCode(generator.get());
}

ReplayLogConstSP ReplayLog::Read(
    const std::string& infilename)
{
  replay_begin_function();
  SPI_PROFILE("spi_replay.ReplayLog.Read");
  try
  {
    const spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog >& i_result = ReplayLog_Helper::Read(
        infilename);
    ReplayLogConstSP o_result = ReplayLog::Wrap(i_result);

    replay_end_function();

    return o_result;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("ReplayLog.Read", e); }
  catch (...)
  { throw replay_catch_all("ReplayLog.Read"); }
}

spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayLog > ReplayLog_Helper::Read(
    const std::string& infilename)
{
    return SPI_NAMESPACE::ReplayLog::Read(infilename);
}

std::vector<spi::MapObjectSP> ReplayLog::items() const
{
    const std::vector<spi::MapConstSP>& i_values = ReplayLog_Helper::get_items(this);

    std::vector<spi::MapObjectSP> values;

    for (size_t i_ = 0; i_ < i_values.size(); ++i_)
        values.push_back(spi::MapObject::Make(i_values[i_]));

    return values;
}

std::vector<spi::MapConstSP> ReplayLog_Helper::get_items(const ReplayLog* o)
{
    ReplayLog::inner_type self = o->get_inner();
    return self->items();
}

std::vector<std::string> ReplayLog::comments() const
{
    inner_type self = get_inner();

    return self->comments();
}

std::vector<std::string> ReplayLog::serviceNames() const
{
    inner_type self = get_inner();

    return self->serviceNames();
}

std::vector<ReplayActionConstSP> ReplayLog::actions() const
{
    const std::vector< spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayAction const > >& i_values = ReplayLog_Helper::get_actions(this);

    std::vector<ReplayActionConstSP> values;

    for (size_t i_ = 0; i_ < i_values.size(); ++i_)
        values.push_back(ReplayAction::Wrap(i_values[i_]));

    return values;
}

std::vector< spi_boost::intrusive_ptr< SPI_NAMESPACE::ReplayAction const > > ReplayLog_Helper::get_actions(const ReplayLog* o)
{
    ReplayLog::inner_type self = o->get_inner();
    return self->actions();
}

/*
****************************************************************************
* DEPRECATED.
****************************************************************************
*/
std::string MapClassName(
    const ReplayMapConstSP& rm)
{
  SPI_PROFILE("spi_replay.MapClassName");
  replay_begin_function();
  try
  {
    const std::string& i_result = MapClassName_Helper(rm);

    replay_end_function();

    return i_result;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("MapClassName", e); }
  catch (...)
  { throw replay_catch_all("MapClassName"); }
}

std::string MapClassName_Helper(
    const ReplayMapConstSP& rm)
{
    return rm->className();
}

/*
****************************************************************************
* DEPRECATED.
****************************************************************************
*/
std::vector<std::string> MapFieldNames(
    const ReplayMapConstSP& rm)
{
  SPI_PROFILE("spi_replay.MapFieldNames");
  replay_begin_function();
  try
  {
    const std::vector<std::string>& i_result = MapFieldNames_Helper(rm);

    replay_end_function();

    return i_result;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("MapFieldNames", e); }
  catch (...)
  { throw replay_catch_all("MapFieldNames"); }
}

std::vector<std::string> MapFieldNames_Helper(
    const ReplayMapConstSP& rm)
{
    return rm->fieldNames();
}

/*
****************************************************************************
* DEPRECATED.
****************************************************************************
*/
int MapRef(
    const ReplayMapConstSP& rm)
{
  SPI_PROFILE("spi_replay.MapRef");
  replay_begin_function();
  try
  {
    int i_result = MapRef_Helper(rm);

    replay_end_function();

    return i_result;
  }
  catch (std::exception& e)
  { throw replay_catch_exception("MapRef", e); }
  catch (...)
  { throw replay_catch_all("MapRef"); }
}

int MapRef_Helper(
    const ReplayMapConstSP& rm)
{
    return rm->ref();
}

/*
****************************************************************************
* DEPRECATED.
*
* Returns the value and the value type for a name in a Map.
*
* Sometimes the same primitive type is returned for different value types -
* hence the need to return the value type to distinguish.
****************************************************************************
*/
void MapGetValue(
    const ReplayMapConstSP& rm,
    const std::string& name,
    spi::Variant& value,
    ValueType& valueType)
{
  SPI_PROFILE("spi_replay.MapGetValue");
  replay_begin_function();
  try
  {

    MapGetValue_Helper(rm, name, value, valueType);

    replay_end_function();
  }
  catch (std::exception& e)
  { throw replay_catch_exception("MapGetValue", e); }
  catch (...)
  { throw replay_catch_all("MapGetValue"); }
}

std::tuple< spi::Variant, ValueType > MapGetValue(
    const ReplayMapConstSP& rm,
    const std::string& name)
{
    spi::Variant value;
    ValueType valueType;

    MapGetValue(rm, name, value, valueType);

    return std::tie(value, valueType);
}

void MapGetValue_Helper(
    const ReplayMapConstSP& rm,
    const std::string& name,
    spi::Variant& value,
    ValueType& valueType)
{
    value = rm->get(name);
    valueType = rm->getType(name);
}

SPI_REPLAY_END_NAMESPACE

