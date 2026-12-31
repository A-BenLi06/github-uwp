#pragma once
#include <stdexcept>
#include <string>
#include <vector>
#define YAML_DECLARE_STATIC
#include "vendor/libyaml/yaml.h"
namespace forms {
struct Node{
    std::string key,value;
    std::vector<Node> children;
    Node const& operator[](std::string const& name)const{
        for(auto& c:children)if(c.key==name)return c;
        static const Node empty;
        return empty;
    }
    bool yes()const{return value=="true"||value=="True"||value=="yes";}
};
struct Parser{
    yaml_parser_t parser{};
    yaml_event_t event{};
    int remaining=3000;
    Parser(){if(!yaml_parser_initialize(&parser))throw std::runtime_error("yaml");}
    Parser(Parser const&)=delete;
    ~Parser(){yaml_event_delete(&event);yaml_parser_delete(&parser);}
    yaml_event_type_t next(){
        yaml_event_delete(&event);
        if(--remaining<0||!yaml_parser_parse(&parser,&event))throw std::runtime_error("invalid yaml");
        return event.type;
    }
    Node read(int depth){
        if(depth>12)throw std::runtime_error("depth");
        Node node;
        if(event.type==YAML_SCALAR_EVENT){
            node.value.assign((char*)event.data.scalar.value,event.data.scalar.length);
            return node;
        }
        bool map=event.type==YAML_MAPPING_START_EVENT;
        if(!map&&event.type!=YAML_SEQUENCE_START_EVENT)throw std::runtime_error("unsupported yaml");
        while(next()!=(map?YAML_MAPPING_END_EVENT:YAML_SEQUENCE_END_EVENT)){
            std::string key;
            if(map){
                if(event.type!=YAML_SCALAR_EVENT)throw std::runtime_error("invalid key");
                key=read(depth+1).value;next();
            }
            auto child=read(depth+1);child.key=key;
            node.children.push_back(std::move(child));
        }
        return node;
    }
    Node parse(std::string const& raw){
        if(raw.size()>100000)throw std::runtime_error("size");
        yaml_parser_set_input_string(&parser,(unsigned char const*)raw.data(),raw.size());
        if(next()!=YAML_STREAM_START_EVENT||next()!=YAML_DOCUMENT_START_EVENT||next()!=YAML_MAPPING_START_EVENT)
            throw std::runtime_error("invalid template");
        auto node=read(0);
        if(next()!=YAML_DOCUMENT_END_EVENT||next()!=YAML_STREAM_END_EVENT)throw std::runtime_error("trailing yaml");
        return node;
    }
};
}
