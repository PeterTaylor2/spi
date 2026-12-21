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
* Source file: spi_replay_replay_helper.cpp
****************************************************************************
*/

#include "spi_replay_replay.hpp"
#include "spi_replay_replay_helper.hpp"
#include "replay_dll_service_manager.hpp"

SPI_REPLAY_BEGIN_NAMESPACE

/*
****************************************************************************
* Implementation of ReplayError
****************************************************************************
*/

ReplayError::outer_type
ReplayError::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayError::outer_type();

    // isInstance
    const ReplayError* p = dynamic_cast<const ReplayError*>(o.get());
    if (p)
        return ReplayError::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayError*>(o2.get());
            if (p)
                return ReplayError::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayError*>(o3.get());
            if (p)
                return ReplayError::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayError::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    obj_map->SetString("error", m_error);
}

spi::ObjectConstSP ReplayError::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    const std::string& error
        = obj_map->GetString("error");

    return new ReplayError(error);
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayError, "ReplayError", replay_service, false, 0);

spi::Value ReplayError_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const std::string& error =
        in_context->ValueToString(in_values[0]);

    const ReplayErrorConstSP& o_result = spi_replay::ReplayError::New(error);
    return spi::ObjectConstSP(o_result);
}

spi::FunctionCaller ReplayError_FunctionCaller = {
    "ReplayError",
    1,
    {
        {"error", spi::ArgType::STRING, "string", 0, false, false}
    },
    ReplayError_caller
};

/*
****************************************************************************
* Implementation of ReplayObjectRef
****************************************************************************
*/

ReplayObjectRef::outer_type
ReplayObjectRef::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayObjectRef::outer_type();

    // isInstance
    const ReplayObjectRef* p = dynamic_cast<const ReplayObjectRef*>(o.get());
    if (p)
        return ReplayObjectRef::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayObjectRef*>(o2.get());
            if (p)
                return ReplayObjectRef::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayObjectRef*>(o3.get());
            if (p)
                return ReplayObjectRef::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayObjectRef::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    obj_map->SetInt("ref", m_ref);
}

spi::ObjectConstSP ReplayObjectRef::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    int ref
        = obj_map->GetInt("ref");

    return new ReplayObjectRef(ref);
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayObjectRef, "ReplayObjectRef", replay_service, false, 0);

spi::Value ReplayObjectRef_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    int ref =
        in_context->ValueToInt(in_values[0]);

    const ReplayObjectRefConstSP& o_result = spi_replay::ReplayObjectRef::New(
        ref);
    return spi::ObjectConstSP(o_result);
}

spi::FunctionCaller ReplayObjectRef_FunctionCaller = {
    "ReplayObjectRef",
    1,
    {
        {"ref", spi::ArgType::INT, "int", 0, false, false}
    },
    ReplayObjectRef_caller
};

/*
****************************************************************************
* Implementation of ReplayMap
****************************************************************************
*/

ReplayMap::outer_type
ReplayMap::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayMap::outer_type();

    // isInstance
    const ReplayMap* p = dynamic_cast<const ReplayMap*>(o.get());
    if (p)
        return ReplayMap::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayMap*>(o2.get());
            if (p)
                return ReplayMap::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayMap*>(o3.get());
            if (p)
                return ReplayMap::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayMap::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    if (!public_only)
    {
        obj_map->SetObject("m", m_m);
    }
    if (public_only)
    {
        obj_map->SetString("className", className());
        obj_map->SetStringVector("fieldNames", fieldNames());
        obj_map->SetInt("ref", ref());
    }
}

spi::ObjectConstSP ReplayMap::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    const spi::MapObjectSP& m
        = obj_map->GetInstance<spi::MapObject>("m", value_to_object);

    return new ReplayMap(m);
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayMap, "ReplayMap", replay_service, false, 0);

spi::Value ReplayMap_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const spi::MapObjectSP& m =
        in_context->ValueToInstance<spi::MapObject>(in_values[0]);

    const ReplayMapConstSP& o_result = spi_replay::ReplayMap::New(m);
    return spi::ObjectConstSP(o_result);
}

spi::FunctionCaller ReplayMap_FunctionCaller = {
    "ReplayMap",
    1,
    {
        {"m", spi::ArgType::OBJECT, "Map", 0, false, false}
    },
    ReplayMap_caller
};

spi::Value ReplayMap_get_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& self =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);
    const std::string& name =
        in_context->ValueToString(in_values[1]);

    const spi::Variant& o_result = self->get(name);
    return o_result.GetValue();
}

spi::FunctionCaller ReplayMap_get_FunctionCaller = {
    "ReplayMap.get",
    2,
    {
        {"self", spi::ArgType::OBJECT, "ReplayMap", false, false, false},
        {"name", spi::ArgType::STRING, "string", 0, false, true}
    },
    ReplayMap_get_caller
};

spi::Value ReplayMap_getType_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& self =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);
    const std::string& name =
        in_context->ValueToString(in_values[1]);

    ValueType o_result = self->getType(name);
    return o_result;
}

spi::FunctionCaller ReplayMap_getType_FunctionCaller = {
    "ReplayMap.getType",
    2,
    {
        {"self", spi::ArgType::OBJECT, "ReplayMap", false, false, false},
        {"name", spi::ArgType::STRING, "string", 0, false, true}
    },
    ReplayMap_getType_caller
};

/*
****************************************************************************
* Implementation of ReplayAction
****************************************************************************
*/

ReplayAction::outer_type
ReplayAction::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayAction::outer_type();

    // isInstance
    const ReplayAction* p = dynamic_cast<const ReplayAction*>(o.get());
    if (p)
        return ReplayAction::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayAction*>(o2.get());
            if (p)
                return ReplayAction::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayAction*>(o3.get());
            if (p)
                return ReplayAction::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayAction::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    if (has_constructor())
    {
        constructor_to_map(obj_map);
        return;
    }
    throw spi::RuntimeError(
        "Cannot convert abstract class with unknown constructor to map");
}

spi::ObjectConstSP ReplayAction::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    spi::ObjectConstSP obj = spi::Object::constructor_from_map(
        obj_map, value_to_object);
    if (obj)
        return obj;
    throw spi::RuntimeError(
        "Cannot create abstract class without constructor");
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayAction, "ReplayAction", replay_service, false, 0);

std::vector<ReplayAction::sub_class_wrapper*> ReplayAction::g_sub_class_wrappers;

/*
****************************************************************************
* Implementation of ReplayFunctionAction
****************************************************************************
*/

ReplayFunctionAction::outer_type
ReplayFunctionAction::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayFunctionAction::outer_type();

    // isInstance
    const ReplayFunctionAction* p = dynamic_cast<const ReplayFunctionAction*>(o.get());
    if (p)
        return ReplayFunctionAction::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayFunctionAction*>(o2.get());
            if (p)
                return ReplayFunctionAction::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayFunctionAction*>(o3.get());
            if (p)
                return ReplayFunctionAction::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayFunctionAction::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    const ReplayMapConstSP& inputs = this->inputs();
    const ReplayMapConstSP& output = this->output();
    const std::string& location = this->location();

    obj_map->SetObject("inputs", inputs);
    obj_map->SetObject("output", output);
    obj_map->SetString("location", location, !public_only && (location.empty()));
}

spi::ObjectConstSP ReplayFunctionAction::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    const ReplayMapConstSP& inputs
        = obj_map->GetInstance<ReplayMap const>("inputs", value_to_object);
    const ReplayMapConstSP& output
        = obj_map->GetInstance<ReplayMap const>("output", value_to_object);
    const std::string& location
        = obj_map->GetString("location", true);

    return ReplayFunctionAction::Make(inputs, output, location);
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayFunctionAction, "ReplayFunctionAction", replay_service, false, 0);

spi::Value ReplayFunctionAction_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& inputs =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);
    const ReplayMapConstSP& output =
        in_context->ValueToInstance<ReplayMap const>(in_values[1]);
    const std::string& location =
        in_context->ValueToString(in_values[2], true, "");

    const ReplayFunctionActionConstSP& o_result = spi_replay::ReplayFunctionAction::New(
        inputs, output, location);
    return spi::ObjectConstSP(o_result);
}

spi::FunctionCaller ReplayFunctionAction_FunctionCaller = {
    "ReplayFunctionAction",
    3,
    {
        {"inputs", spi::ArgType::OBJECT, "ReplayMap", 0, false, false},
        {"output", spi::ArgType::OBJECT, "ReplayMap", 0, false, false},
        {"location", spi::ArgType::STRING, "string", 0, true, false}
    },
    ReplayFunctionAction_caller
};

/*
****************************************************************************
* Implementation of ReplayObjectAction
****************************************************************************
*/

ReplayObjectAction::outer_type
ReplayObjectAction::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayObjectAction::outer_type();

    // isInstance
    const ReplayObjectAction* p = dynamic_cast<const ReplayObjectAction*>(o.get());
    if (p)
        return ReplayObjectAction::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayObjectAction*>(o2.get());
            if (p)
                return ReplayObjectAction::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayObjectAction*>(o3.get());
            if (p)
                return ReplayObjectAction::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayObjectAction::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    const ReplayMapConstSP& inputs = this->inputs();

    obj_map->SetObject("inputs", inputs);
}

spi::ObjectConstSP ReplayObjectAction::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    const ReplayMapConstSP& inputs
        = obj_map->GetInstance<ReplayMap const>("inputs", value_to_object);

    return ReplayObjectAction::Make(inputs);
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayObjectAction, "ReplayObjectAction", replay_service, false, 0);

spi::Value ReplayObjectAction_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& inputs =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);

    const ReplayObjectActionConstSP& o_result = spi_replay::ReplayObjectAction::New(
        inputs);
    return spi::ObjectConstSP(o_result);
}

spi::FunctionCaller ReplayObjectAction_FunctionCaller = {
    "ReplayObjectAction",
    1,
    {
        {"inputs", spi::ArgType::OBJECT, "ReplayMap", 0, false, false}
    },
    ReplayObjectAction_caller
};

/*
****************************************************************************
* Implementation of ReplayCodeGenerator
****************************************************************************
*/

ReplayCodeGenerator::outer_type
ReplayCodeGenerator::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayCodeGenerator::outer_type();

    // isInstance
    const ReplayCodeGenerator* p = dynamic_cast<const ReplayCodeGenerator*>(o.get());
    if (p)
        return ReplayCodeGenerator::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayCodeGenerator*>(o2.get());
            if (p)
                return ReplayCodeGenerator::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayCodeGenerator*>(o3.get());
            if (p)
                return ReplayCodeGenerator::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayCodeGenerator::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    if (has_constructor())
    {
        constructor_to_map(obj_map);
        return;
    }
    throw spi::RuntimeError(
        "Cannot convert abstract class with unknown constructor to map");
}

spi::ObjectConstSP ReplayCodeGenerator::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    spi::ObjectConstSP obj = spi::Object::constructor_from_map(
        obj_map, value_to_object);
    if (obj)
        return obj;
    throw spi::RuntimeError(
        "Cannot create abstract class without constructor");
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayCodeGenerator, "ReplayCodeGenerator", replay_service, false, 0);

std::vector<ReplayCodeGenerator::sub_class_wrapper*> ReplayCodeGenerator::g_sub_class_wrappers;

spi::Value ReplayCodeGenerator_GenerateFunction_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayCodeGeneratorConstSP& self =
        in_context->ValueToInstance<ReplayCodeGenerator const>(in_values[0]);
    const ReplayFunctionActionConstSP& action =
        in_context->ValueToInstance<ReplayFunctionAction const>(in_values[1]);

    self->GenerateFunction(action);
    return spi::Value();
}

spi::FunctionCaller ReplayCodeGenerator_GenerateFunction_FunctionCaller = {
    "ReplayCodeGenerator.GenerateFunction",
    2,
    {
        {"self", spi::ArgType::OBJECT, "ReplayCodeGenerator", false, false, false},
        {"action", spi::ArgType::OBJECT, "ReplayFunctionAction", 0, false, true}
    },
    ReplayCodeGenerator_GenerateFunction_caller
};

spi::Value ReplayCodeGenerator_GenerateObject_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayCodeGeneratorConstSP& self =
        in_context->ValueToInstance<ReplayCodeGenerator const>(in_values[0]);
    const ReplayObjectActionConstSP& action =
        in_context->ValueToInstance<ReplayObjectAction const>(in_values[1]);

    self->GenerateObject(action);
    return spi::Value();
}

spi::FunctionCaller ReplayCodeGenerator_GenerateObject_FunctionCaller = {
    "ReplayCodeGenerator.GenerateObject",
    2,
    {
        {"self", spi::ArgType::OBJECT, "ReplayCodeGenerator", false, false, false},
        {"action", spi::ArgType::OBJECT, "ReplayObjectAction", 0, false, true}
    },
    ReplayCodeGenerator_GenerateObject_caller
};

/*
****************************************************************************
* Implementation of ReplayLog
****************************************************************************
*/

ReplayLog::outer_type
ReplayLog::Coerce(const spi::ObjectConstSP& o)
{
    // isNull
    if (!o)
        return ReplayLog::outer_type();

    // isInstance
    const ReplayLog* p = dynamic_cast<const ReplayLog*>(o.get());
    if (p)
        return ReplayLog::outer_type(p);

    spi::ObjectType* ot = &object_type;
    spi::ObjectConstSP o2;

    // service coercion if the input object is from another service
    if (ot->get_service() != o->get_service())
    {
        o2 = o->service_coercion(ot->get_service());
        if (o2)
        {
            p = dynamic_cast<const ReplayLog*>(o2.get());
            if (p)
                return ReplayLog::outer_type(p);
        }
        else
        {
            o2 = o;
        }
    }
    else
    {
        o2 = o;
    }

    // coerceTo if the input object has a different name
    if (strcmp(ot->get_class_name(), o2->get_class_name()) != 0)
    {
        spi::ObjectConstSP o3 = o2->coerce_to_object(ot->get_class_name());
        if (o3)
        {
            p = dynamic_cast<const ReplayLog*>(o3.get());
            if (p)
                return ReplayLog::outer_type(p);
        }
    }

    SPI_THROW_RUNTIME_ERROR(o->get_class_name()
        << " is neither " << ot->get_class_name()
        << " nor a sub-class of " << ot->get_class_name());
}

void ReplayLog::to_map(
    spi::IObjectMap* obj_map, bool public_only) const
{
    const std::vector<spi::MapObjectSP>& items = this->items();
    const std::vector<std::string>& comments = this->comments();
    const std::vector<std::string>& serviceNames = this->serviceNames();

    obj_map->SetInstanceVector<spi::MapObject>("items", items);
    obj_map->SetStringVector("comments", comments);
    obj_map->SetStringVector("serviceNames", serviceNames);
    if (public_only)
    {
        obj_map->SetInstanceVector<ReplayAction const>("actions", this->actions());
    }
}

spi::ObjectConstSP ReplayLog::object_from_map(
    spi::IObjectMap* obj_map,
    spi::ValueToObject& value_to_object)
{
    const std::vector<spi::MapObjectSP>& items
        = obj_map->GetInstanceVector<spi::MapObject>("items", value_to_object);
    const std::vector<std::string>& comments
        = obj_map->GetStringVector("comments");
    const std::vector<std::string>& serviceNames
        = obj_map->GetStringVector("serviceNames");

    return ReplayLog::Make(items, comments, serviceNames);
}

SPI_IMPLEMENT_OBJECT_TYPE(ReplayLog, "ReplayLog", replay_service, false, 0);

spi::Value ReplayLog_generateCode_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayLogConstSP& self =
        in_context->ValueToInstance<ReplayLog const>(in_values[0]);
    const ReplayCodeGeneratorConstSP& generator =
        in_context->ValueToInstance<ReplayCodeGenerator const>(in_values[1]);

    self->generateCode(generator);
    return spi::Value();
}

spi::FunctionCaller ReplayLog_generateCode_FunctionCaller = {
    "ReplayLog.generateCode",
    2,
    {
        {"self", spi::ArgType::OBJECT, "ReplayLog", false, false, false},
        {"generator", spi::ArgType::OBJECT, "ReplayCodeGenerator", 0, false, true}
    },
    ReplayLog_generateCode_caller
};

spi::Value ReplayLog_Read_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const std::string& infilename =
        in_context->ValueToString(in_values[0]);

    const ReplayLogConstSP& o_result = spi_replay::ReplayLog::Read(infilename);
    return spi::ObjectConstSP(o_result);
}

spi::FunctionCaller ReplayLog_Read_FunctionCaller = {
    "ReplayLog.Read",
    1,
    {
        {"infilename", spi::ArgType::STRING, "string", 0, false, true}
    },
    ReplayLog_Read_caller
};

spi::Value MapClassName_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& rm =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);

    const std::string& o_result = spi_replay::MapClassName(rm);
    return o_result;
}

spi::FunctionCaller MapClassName_FunctionCaller = {
    "MapClassName",
    1,
    {
        {"rm", spi::ArgType::OBJECT, "ReplayMap", 0, false, true}
    },
    MapClassName_caller
};

spi::Value MapFieldNames_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& rm =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);

    const std::vector<std::string>& o_result = spi_replay::MapFieldNames(rm);
    return o_result;
}

spi::FunctionCaller MapFieldNames_FunctionCaller = {
    "MapFieldNames",
    1,
    {
        {"rm", spi::ArgType::OBJECT, "ReplayMap", 0, false, false}
    },
    MapFieldNames_caller
};

spi::Value MapRef_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& rm =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);

    int o_result = spi_replay::MapRef(rm);
    return o_result;
}

spi::FunctionCaller MapRef_FunctionCaller = {
    "MapRef",
    1,
    {
        {"rm", spi::ArgType::OBJECT, "ReplayMap", 0, false, true}
    },
    MapRef_caller
};

spi::Value MapGetValue_caller(
    const spi::InputContext*       in_context,
    const std::vector<spi::Value>& in_values)
{
    const ReplayMapConstSP& rm =
        in_context->ValueToInstance<ReplayMap const>(in_values[0]);
    const std::string& name =
        in_context->ValueToString(in_values[1]);

    spi::Variant value;
    ValueType valueType;

    spi_replay::MapGetValue(rm, name, value, valueType);

    std::vector<spi::Value> values_;
    values_.push_back(value.GetValue());
    values_.push_back(valueType);

    return spi::Value(values_);
}

spi::FunctionCaller MapGetValue_FunctionCaller = {
    "MapGetValue",
    2,
    {
        {"rm", spi::ArgType::OBJECT, "ReplayMap", 0, false, true},
        {"name", spi::ArgType::STRING, "string", 0, false, true}
    },
    MapGetValue_caller
};

void replay_register_object_types(const spi::ServiceSP& svc)
{
    svc->add_object_type(&ReplayError::object_type);
    svc->add_function_caller(&ReplayError_FunctionCaller);
    svc->add_object_type(&ReplayObjectRef::object_type);
    svc->add_function_caller(&ReplayObjectRef_FunctionCaller);
    svc->add_object_type(&ReplayMap::object_type);
    svc->add_function_caller(&ReplayMap_FunctionCaller);
    svc->add_function_caller(&ReplayMap_get_FunctionCaller);
    svc->add_function_caller(&ReplayMap_getType_FunctionCaller);
    svc->add_object_type(&ReplayAction::object_type);
    svc->add_object_type(&ReplayFunctionAction::object_type);
    svc->add_function_caller(&ReplayFunctionAction_FunctionCaller);
    ReplayAction::g_sub_class_wrappers.push_back(ReplayFunctionAction::BaseWrap);
    svc->add_object_type(&ReplayObjectAction::object_type);
    svc->add_function_caller(&ReplayObjectAction_FunctionCaller);
    ReplayAction::g_sub_class_wrappers.push_back(ReplayObjectAction::BaseWrap);
    svc->add_object_type(&ReplayCodeGenerator::object_type);
    svc->add_function_caller(&ReplayCodeGenerator_GenerateFunction_FunctionCaller);
    svc->add_function_caller(&ReplayCodeGenerator_GenerateObject_FunctionCaller);
    svc->add_object_type(&ReplayLog::object_type);
    svc->add_function_caller(&ReplayLog_generateCode_FunctionCaller);
    svc->add_function_caller(&ReplayLog_Read_FunctionCaller);
    svc->add_function_caller(&MapClassName_FunctionCaller);
    svc->add_function_caller(&MapFieldNames_FunctionCaller);
    svc->add_function_caller(&MapRef_FunctionCaller);
    svc->add_function_caller(&MapGetValue_FunctionCaller);
}

SPI_REPLAY_END_NAMESPACE

