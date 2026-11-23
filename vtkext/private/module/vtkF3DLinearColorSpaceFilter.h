#include <vtkImageAlgorithm.h>
#include <vtkTypeMacro.h>

class vtkF3DLinearColorSpaceFilter : public vtkImageAlgorihm
{
	public:
		static vtkf3DLinearColorSpaceFilter* New();
		vtkTypeMacro(vtkF3DLinearColorSpaceFilter,vtkImageAlgorithm);
	protected:
		vtkF3DLinearColorSpaceFilter() = default;
		~vtkF3DLinearColorSpaceFilter() override = default;
	
	int RequestData(vtkInformation*,vtkInformationVector**,vtkInformationVector*) override;

	private:
	vtkF3DLinearColorSpaceFilter(const vtkF3DLinearColorSpaceFilter&) = delete;
	void operator=(const vtkF3DLinearColorSpaceFilter&) = delete;
};

#endif
