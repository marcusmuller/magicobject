#include <SketchUpAPI/sketchup.h>
#include <SketchUpAPI/length_formatter.h>

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;

void Check(SUResult result)
{
    if (result!=SU_ERROR_NONE)
        throw std::runtime_error("SketchUp SDK read failure");
}

template<class Ref, SUResult (*Release)(Ref*)>
struct Owned {
    Ref value = SU_INVALID;
    ~Owned() { if (SUIsValid(value)) Release(&value); }
};

template<class Ref>
std::vector<Ref> Entities(SUEntitiesRef parent,SUResult (*count)(SUEntitiesRef,size_t*),
    SUResult (*get)(SUEntitiesRef,size_t,Ref*,size_t*))
{
    size_t size=0;
    Check(count(parent,&size));
    std::vector<Ref> result(size);
    if (size) {
        Check(get(parent,size,result.data(),&size));
        result.resize(size);
    }
    return result;
}

std::string Utf8(const fs::path& path)
{
    const auto bytes=path.u8string();
    return {bytes.begin(),bytes.end()};
}

std::string Xml(std::string value)
{
    std::string result;
    for (char c : value) {
        switch (c) {
            case '<': result+="&lt;"; break;
            case '>': result+="&gt;"; break;
            case '&': result+="&amp;"; break;
            case '"': result+="&quot;"; break;
            default: if (static_cast<unsigned char>(c)>=32) result+=c; break;
        }
    }
    return result;
}

bool Visible(SUDrawingElementRef element)
{
    bool hidden=false, visible=true;
    SULayerRef tag=SU_INVALID;
    SUDrawingElementGetHidden(element,&hidden);
    if (SUDrawingElementGetLayer(element,&tag)==SU_ERROR_NONE)
        SULayerGetVisibility(tag,&visible);
    return !hidden && visible;
}

SUMaterialRef Inherited(SUDrawingElementRef element,SUMaterialRef parent)
{
    SUMaterialRef material=SU_INVALID;
    return SUDrawingElementGetMaterial(element,&material)==SU_ERROR_NONE ? material : parent;
}

struct Material {
    size_t id=0;
    SUColor color{166,176,184,255};
    std::string name, picture;
    double s=1., t=1.;
};

struct Geometry {
    std::vector<SUPoint3D> points;
    std::vector<std::array<double,2>> uvs;
    std::map<size_t,std::vector<size_t>> triangles;
};

class Export {
    const fs::path folder;
    std::ostream& shapes;
    std::map<void*,Material> materials;
    std::vector<std::vector<size_t>> instances;

    const Material& ReadMaterial(SUMaterialRef handle)
    {
        auto [it,added]=materials.try_emplace(handle.ptr);
        auto& material=it->second;
        if (!added)
            return material;
        material.id=materials.size();
        material.name="Superfície "+std::to_string(material.id);
        if (!SUIsValid(handle))
            return material;
        Owned<SUStringRef,SUStringRelease> name;
        size_t length=0;
        if (SUStringCreate(&name.value)==SU_ERROR_NONE && SUMaterialGetName(handle,&name.value)==SU_ERROR_NONE &&
                SUStringGetUTF8Length(name.value,&length)==SU_ERROR_NONE && length) {
            std::string text(length+1,'\0');
            if (SUStringGetUTF8(name.value,text.size(),text.data(),&length)==SU_ERROR_NONE) {
                text.resize(std::char_traits<char>::length(text.c_str()));
                material.name=std::move(text);
            }
        }
        SUMaterialGetColor(handle,&material.color);
        SUTextureRef texture=SU_INVALID;
        if (SUMaterialGetTexture(handle,&texture)==SU_ERROR_NONE) {
            size_t w=0,h=0;
            SUTextureGetDimensions(texture,&w,&h,&material.s,&material.t);
            Owned<SUImageRepRef,SUImageRepRelease> image;
            if (w && h && w<=64000000/h && SUImageRepCreate(&image.value)==SU_ERROR_NONE &&
                    SUTextureGetColorizedImageRep(texture,&image.value)==SU_ERROR_NONE) {
                auto filename="surface_"+std::to_string(material.id)+".png";
                if (SUImageRepSaveToFile(image.value,Utf8(folder/filename).c_str())==SU_ERROR_NONE)
                    material.picture=std::move(filename);
            }
        }
        return material;
    }

    void AddFace(Geometry& mesh,SUFaceRef face,const SUTransformation& transform,bool mirrored,SUMaterialRef parent)
    {
        if (!Visible(SUFaceToDrawingElement(face)))
            return;
        Owned<SUMeshHelperRef,SUMeshHelperRelease> helper;
        Check(SUMeshHelperCreate(&helper.value,face));
        size_t vertices=0,triangles=0;
        Check(SUMeshHelperGetNumVertices(helper.value,&vertices));
        Check(SUMeshHelperGetNumTriangles(helper.value,&triangles));
        if (!vertices || !triangles)
            return;
        std::vector<SUPoint3D> points(vertices),stq(vertices);
        std::vector<size_t> indices(triangles*3);
        size_t read=0;
        Check(SUMeshHelperGetVertices(helper.value,vertices,points.data(),&read));
        if (read!=vertices)
            throw std::runtime_error("SketchUp mesh vertex mismatch");
        Check(SUMeshHelperGetVertexIndices(helper.value,indices.size(),indices.data(),&read));
        if (read!=indices.size())
            throw std::runtime_error("SketchUp mesh index mismatch");
        SUMaterialRef handle=SU_INVALID;
        bool back=false;
        if (SUFaceGetFrontMaterial(face,&handle)!=SU_ERROR_NONE &&
                !(back=SUFaceGetBackMaterial(face,&handle)==SU_ERROR_NONE))
            handle=parent;
        const auto& material=ReadMaterial(handle);
        const bool inherited=!back && SUIsValid(handle) && handle.ptr==parent.ptr &&
            SUFaceGetFrontMaterial(face,&handle)!=SU_ERROR_NONE;
        const bool mapped=!material.picture.empty() && (back ?
            SUMeshHelperGetBackSTQCoords(helper.value,vertices,stq.data(),&read) :
            SUMeshHelperGetFrontSTQCoords(helper.value,vertices,stq.data(),&read))==SU_ERROR_NONE && read==vertices;
        auto& faces=mesh.triangles[material.id];
        const auto offset=mesh.points.size();
        for (size_t i=0; i<vertices; ++i) {
            Check(SUPoint3DTransform(&transform,&points[i]));
            mesh.points.push_back(points[i]);
            const auto uv=stq[i];
            mesh.uvs.push_back(mapped && std::abs(uv.z)>1e-12 ?
                std::array<double,2>{uv.x/uv.z*(inherited ? material.s : 1.),
                    uv.y/uv.z*(inherited ? material.t : 1.)} : std::array<double,2>{0.,0.});
        }
        for (size_t i=0; i<indices.size(); i+=3) {
            for (size_t j : {size_t{0},mirrored ? size_t{2} : size_t{1},mirrored ? size_t{1} : size_t{2}}) {
                if (indices[i+j]>=vertices)
                    throw std::runtime_error("SketchUp mesh index out of range");
                faces.push_back(offset+indices[i+j]);
            }
        }
    }

    void WriteGeometry(const Geometry& mesh)
    {
        if (mesh.triangles.empty())
            return;
        const auto id="g"+std::to_string(instances.size()+1);
        instances.emplace_back();
        shapes << "<geometry id='" << id << "'><mesh><source id='" << id << "-p'><float_array id='" << id
               << "-pa' count='" << mesh.points.size()*3 << "'>";
        for (const auto p : mesh.points)
            shapes << p.x << ' ' << p.y << ' ' << p.z << ' ';
        shapes << "</float_array><technique_common><accessor source='#" << id << "-pa' count='"
               << mesh.points.size() << "' stride='3'><param name='X' type='float'/><param name='Y' type='float'/>"
                  "<param name='Z' type='float'/></accessor></technique_common></source><source id='" << id
               << "-u'><float_array id='" << id << "-ua' count='" << mesh.uvs.size()*2 << "'>";
        for (const auto uv : mesh.uvs)
            shapes << uv[0] << ' ' << uv[1] << ' ';
        shapes << "</float_array><technique_common><accessor source='#" << id << "-ua' count='" << mesh.uvs.size()
               << "' stride='2'><param name='S' type='float'/><param name='T' type='float'/>"
                  "</accessor></technique_common></source><vertices id='" << id
               << "-v'><input semantic='POSITION' source='#" << id << "-p'/></vertices>";
        for (const auto& [material,indices] : mesh.triangles) {
            instances.back().push_back(material);
            shapes << "<triangles material='m" << material << "' count='" << indices.size()/3
                   << "'><input semantic='VERTEX' source='#" << id << "-v' offset='0'/>"
                      "<input semantic='TEXCOORD' source='#" << id << "-u' offset='0' set='0'/><p>";
            for (const auto index : indices)
                shapes << index << ' ';
            shapes << "</p></triangles>";
        }
        shapes << "</mesh></geometry>\n";
    }

public:
    Export(fs::path destination,std::ostream& geometry) : folder(std::move(destination)), shapes(geometry) {}

    void Visit(SUEntitiesRef entities,const SUTransformation& transform,SUMaterialRef parent,int depth=0)
    {
        if (depth>128)
            throw std::runtime_error("SketchUp nesting limit");
        {
            Geometry mesh;
            bool mirrored=false;
            SUTransformationIsMirrored(&transform,&mirrored);
            for (const auto face : Entities(entities,SUEntitiesGetNumFaces,SUEntitiesGetFaces))
                AddFace(mesh,face,transform,mirrored,parent);
            WriteGeometry(mesh);
        }
        auto visitChild = [&](SUDrawingElementRef element,SUEntitiesRef child,const SUTransformation& local) {
            if (!Visible(element))
                return;
            SUTransformation world{};
            Check(SUTransformationMultiply(&transform,&local,&world));
            Visit(child,world,Inherited(element,parent),depth+1);
        };
        for (const auto group : Entities(entities,SUEntitiesGetNumGroups,SUEntitiesGetGroups)) {
            SUEntitiesRef child=SU_INVALID;
            SUTransformation local{};
            Check(SUGroupGetEntities(group,&child));
            Check(SUGroupGetTransform(group,&local));
            visitChild(SUGroupToDrawingElement(group),child,local);
        }
        for (const auto instance : Entities(entities,SUEntitiesGetNumInstances,SUEntitiesGetInstances)) {
            SUComponentDefinitionRef definition=SU_INVALID;
            SUEntitiesRef child=SU_INVALID;
            SUTransformation local{};
            Check(SUComponentInstanceGetDefinition(instance,&definition));
            Check(SUComponentDefinitionGetEntities(definition,&child));
            Check(SUComponentInstanceGetTransform(instance,&local));
            visitChild(SUComponentInstanceToDrawingElement(instance),child,local);
        }
    }

    bool Write(std::ostream& output,std::istream& geometry)
    {
        if (instances.empty())
            return false;
        output.imbue(std::locale::classic());
        output << std::setprecision(9) << "<?xml version='1.0' encoding='UTF-8'?>\n"
            "<COLLADA xmlns='http://www.collada.org/2005/11/COLLADASchema' version='1.4.1'>"
            "<asset><unit name='inch' meter='0.0254'/><up_axis>Z_UP</up_axis></asset><library_images>";
        for (const auto& [handle,m] : materials)
            if (!m.picture.empty())
                output << "<image id='i" << m.id << "'><init_from>" << m.picture << "</init_from></image>";
        output << "</library_images><library_effects>";
        for (const auto& [handle,m] : materials) {
            output << "<effect id='e" << m.id << "'><profile_COMMON>";
            if (!m.picture.empty())
                output << "<newparam sid='image'><surface type='2D'><init_from>i" << m.id
                    << "</init_from></surface></newparam><newparam sid='sampler'><sampler2D><source>image</source>"
                       "</sampler2D></newparam>";
            output << "<technique sid='common'><lambert><diffuse>";
            if (m.picture.empty())
                output << "<color>" << m.color.red/255. << ' ' << m.color.green/255. << ' ' << m.color.blue/255.
                       << " 1</color>";
            else
                output << "<texture texture='sampler' texcoord='UVSET0'/>";
            output << "</diffuse></lambert></technique></profile_COMMON></effect>";
        }
        output << "</library_effects><library_materials>";
        for (const auto& [handle,m] : materials)
            output << "<material id='m" << m.id << "' name=\"" << Xml(m.name)
                   << "\"><instance_effect url='#e" << m.id << "'/></material>";
        output << "</library_materials><library_geometries>" << geometry.rdbuf()
               << "</library_geometries><library_visual_scenes><visual_scene id='scene'>";
        for (size_t i=0; i<instances.size(); ++i) {
            output << "<node id='n" << i+1 << "'><instance_geometry url='#g" << i+1
                   << "'><bind_material><technique_common>";
            for (const auto material : instances[i])
                output << "<instance_material symbol='m" << material << "' target='#m" << material
                       << "'><bind_vertex_input semantic='UVSET0' input_semantic='TEXCOORD' input_set='0'/>"
                          "</instance_material>";
            output << "</technique_common></bind_material></instance_geometry></node>";
        }
        output << "</visual_scene></library_visual_scenes><scene><instance_visual_scene url='#scene'/></scene></COLLADA>";
        return bool(output.flush());
    }
};
}

int wmain(int argc,wchar_t** argv)
{
    if (argc!=3)
        return 10;
    try {
        SUInitialize();
        struct Terminate { ~Terminate() { SUTerminate(); } } sdk;
        Owned<SUModelRef,SUModelRelease> model;
        SUModelLoadStatus status{};
        if (SUModelCreateFromFileWithStatus(&model.value,Utf8(argv[1]).c_str(),&status)!=SU_ERROR_NONE)
            return 11;
        Owned<SULengthFormatterRef,SULengthFormatterRelease> formatter;
        SULengthUnitType units{};
        if (SULengthFormatterCreate(&formatter.value)==SU_ERROR_NONE &&
                SUModelGetLengthFormatter(model.value,&formatter.value)==SU_ERROR_NONE &&
                SULengthFormatterGetUnits(formatter.value,&units)==SU_ERROR_NONE) {
            std::ofstream metadata(fs::path(argv[2]).parent_path()/L"model-unit.txt");
            metadata << static_cast<int>(units);
        }
        SUEntitiesRef root=SU_INVALID;
        Check(SUModelGetEntities(model.value,&root));
        const fs::path output=argv[2];
        const auto scratch=output.parent_path()/L"geometry.xml";
        std::ofstream shapes(scratch,std::ios::binary);
        shapes.imbue(std::locale::classic());
        shapes << std::setprecision(12);
        Export conversion(output.parent_path(),shapes);
        const SUTransformation identity{{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}};
        conversion.Visit(root,identity,SU_INVALID);
        shapes.close();
        if (!shapes)
            return 12;
        std::ifstream geometry(scratch,std::ios::binary);
        std::ofstream result(output,std::ios::binary);
        if (!conversion.Write(result,geometry))
            return 13;
        return status==SUModelLoadStatus_Success_MoreRecent ? 2 : 0;
    } catch (...) {
        return 12;
    }
}
